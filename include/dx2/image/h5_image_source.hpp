/**
 * @file h5_image_source.hpp
 * @brief ImageSource over the three-dimensional image data of a NeXus file.
 *
 * The dataset named by the caller, /entry/data/data by default, is one of
 * three things: a plain {frames, slow, fast} dataset, perhaps behind a
 * soft or external link; a virtual dataset stitching frame ranges from
 * several files; or absent, with the frames in sibling datasets
 * data_000001, data_000002 and so on. All three are flattened at open
 * into a table of sources, the real datasets, and segments, which run of
 * frames comes from which source at what offset. Every read locates its
 * frame in that table and then works on one plain dataset.
 *
 * A source stored one chunk per frame offers each frame as its chunk,
 * decoded by ChunkDecoder or by the caller. The chunk bytes are read with
 * pread on dx2's own descriptor after one HDF5 call for the address and
 * size, so the library's global lock covers a lookup, not the transfer.
 * That is sound because the sec2 driver stores the file as one byte
 * stream and because a SWMR writer flushes a chunk before the index entry
 * that points at it and never reuses freed space while the file is open.
 * Other drivers, or direct_io off, go through H5Dread_chunk for the same
 * bytes. Anything not chunked per frame, including a virtual dataset
 * whose mappings are not whole frames, is read with a hyperslab H5Dread
 * through HDF5's own filters, which needs the filter plugin loadable, and
 * offers no raw chunks.
 *
 * Shape and pixel type come from the dataset in the master; the filter
 * pipeline from the first source to open, and every later source must
 * match both. In SWMR mode a source file may appear and grow after open,
 * so a virtual dataset opens on its mapping alone before any data file
 * exists. A plain dataset behind a link to a missing file, and the
 * numbered layout with a missing file, cannot be awaited: the master
 * holds no shape or count for them. Relative source names are searched
 * in HDF5's own order so the raw path and the fallback agree.
 *
 * Handles are shared by every thread without a dx2 mutex, which is why
 * the constructor requires a thread-safe HDF5. HDF5 shares one file
 * object per process, so two opens of one file in a process must agree on
 * the SWMR flag.
 */

#pragma once

#include "dx2/h5/h5utils.hpp"
#include "dx2/image/chunk_decoder.hpp"
#include "dx2/image/image_source.hpp"
#include <atomic>
#include <chrono>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace dx2 {

class H5ImageSource : public ImageSource {
public:
  struct Options {
    /// Path of the image dataset within the master file.
    std::string dataset_path = "/entry/data/data";
    /// Open for single-writer multiple-reader access: sources may appear
    /// and grow after open.
    bool swmr = false;
    /// Shortest gap between two H5Drefresh calls on one source.
    std::chrono::milliseconds refresh_min_interval{20};
    /// Fetch raw chunks with pread where the file's driver allows it.
    bool direct_io = true;
    /// Directory tried for relative source file names after the
    /// environment variables and before the master's directory.
    std::optional<std::filesystem::path> vds_prefix;
    /// Every call on this source comes from one thread, so an HDF5 built
    /// without its global lock is acceptable.
    bool single_threaded = false;
  };

  /// A real dataset the frames are read from, as the caller sees it.
  struct SourceInfo {
    std::filesystem::path file;
    std::string dataset;
    /// Frames the dataset held when last opened or refreshed; 0 while the
    /// file is still awaited.
    size_t num_frames;
    bool open;
    /// Raw chunks of this source are fetched with pread.
    bool direct_io;
  };

  /**
   * @param path The NeXus master file.
   * @throws std::runtime_error if the HDF5 library is not thread-safe and
   * single_threaded is not set, since reads from several threads would
   * then corrupt the library's state silently.
   * @throws std::runtime_error if the master, a source file or a source
   * dataset cannot be opened, no source file exists yet, or a source is
   * not {frames, slow, fast} of the same shape and type as the others.
   */
  H5ImageSource(const std::filesystem::path &path, Options options);
  explicit H5ImageSource(const std::filesystem::path &path);

  size_t num_frames() const override;
  FrameShape shape() const override { return shape_; }
  PixelType pixel_type() const override { return pixel_type_; }
  const FilterPipeline &filters() const override;
  Compression compression() const override { return filters().summary(); }
  bool supports_raw_chunks() const override { return raw_chunks_.load(); }
  size_t max_raw_chunk_bytes() const override;

  std::optional<ChunkInfo> chunk_info(size_t frame) override;
  bool frame_available(size_t frame) override;
  RawChunk read_raw_chunk(size_t frame, std::span<std::byte> dst) override;
  void read_frame_into(size_t frame, FrameView dst) override;

  const std::filesystem::path &path() const { return path_; }
  const Options &options() const { return options_; }
  /// The open master file, borrowed for as long as this source lives. It
  /// is the handle to read the file's metadata through, since HDF5 shares
  /// one file object per process and a second open with a different SWMR
  /// flag fails.
  hid_t master() const { return master_; }
  /// The datasets frames are read from, in order of first use.
  std::vector<SourceInfo> sources() const;

private:
  /// A real dataset. The handles are set once, under the mutex, and read
  /// without it after `open` is seen true; the frame count follows the
  /// extent as last read.
  struct Source {
    std::filesystem::path file;
    std::string dataset;
    std::mutex mutex;
    std::atomic<bool> open{false};
    h5utils::H5File file_handle;
    h5utils::H5Dataset dataset_handle;
    std::atomic<size_t> num_frames{0};
    bool one_chunk_per_frame = false;
    FilterPipeline filters;
    std::optional<ChunkDecoder> decoder;
    std::chrono::steady_clock::time_point last_refresh{};
    /// Descriptor for pread, or -1 when chunks go through HDF5.
    int fd = -1;
    /// Bytes to add to a chunk address to reach its file offset.
    uint64_t address_offset = 0;
    ~Source();
  };
  /// A run of virtual frames starting at `first`, stored from frame
  /// `source_first` of sources_[source]. A fixed run holds `count`
  /// frames; an unlimited one holds whatever the source has from
  /// `source_first` on.
  struct Segment {
    size_t first;
    size_t count;
    size_t source;
    size_t source_first;
    bool unlimited;
  };
  /// A frame located in its source.
  struct Located {
    Source &source;
    size_t local;
  };

  void discover_layout();
  void add_virtual_segments(hid_t vds, const std::filesystem::path &vds_file);
  void add_numbered_datasets();
  size_t add_source(const std::filesystem::path &file,
                    const std::string &dataset, bool file_exists);
  void open_dataset(Source &source);
  void open_direct(Source &source);
  void check_matches_reference(const Source &source) const;
  void take_shape_from(hid_t dataset);
  void adopt_reference(size_t index);
  bool ensure_open(Source &source);
  void refresh(Source &source);
  size_t segment_frames(const Segment &segment) const;
  std::optional<Located> locate(size_t frame);
  Located locate_open(size_t frame);
  std::optional<ChunkInfo> query_chunk(Located at, size_t frame);
  void read_frame_hyperslab(Located at, FrameView dst);

  std::filesystem::path path_;
  Options options_;
  h5utils::H5File master_;
  std::vector<std::unique_ptr<Source>> sources_;
  std::vector<Segment> segments_;
  /// The first source to open sets the pipeline and whether raw chunks
  /// are offered; -1 until one has. Claimed under reference_mutex_.
  std::atomic<ptrdiff_t> reference_{-1};
  std::mutex reference_mutex_;
  FrameShape shape_{};
  PixelType pixel_type_{};
  std::atomic<bool> raw_chunks_{false};
};

inline H5ImageSource::H5ImageSource(const std::filesystem::path &path)
    : H5ImageSource(path, Options{}) {}

} // namespace dx2
