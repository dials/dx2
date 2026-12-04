#include <dx2/h5/h5utils.hpp>
#include <dx2/nxmx.hpp>
#include <filesystem>
#include <gtest/gtest.h>
#include <hdf5.h>
#include <optional>
#include <string>
#include <unistd.h>
#include <vector>

using dx2::FrameShape;
using dx2::PixelType;

namespace {

constexpr size_t SLOW = 24;
constexpr size_t FAST = 40;
constexpr size_t NUM_ANGLES = 10;

/// A per-process scratch directory; files are removed with it.
std::filesystem::path scratch_dir() {
  static const std::filesystem::path dir =
      std::filesystem::temp_directory_path() /
      ("dx2_nxmx_" + std::to_string(getpid()));
  std::filesystem::create_directories(dir);
  return dir;
}

void write_string_attribute(hid_t object, const char *name,
                            const std::string &value) {
  h5utils::H5Type type(H5Tcopy(H5T_C_S1));
  H5Tset_size(type, value.size() + 1);
  h5utils::H5Space space(H5Screate(H5S_SCALAR));
  h5utils::H5Attr attr(
      H5Acreate2(object, name, type, space, H5P_DEFAULT, H5P_DEFAULT));
  ASSERT_GE(H5Awrite(attr, type, value.c_str()), 0)
      << "failed to write attribute " << name;
}

/// Writes a 1-D double dataset carrying a units attribute and, when given,
/// a three-component vector attribute as NXmx axes have.
void write_values(hid_t group, const char *name,
                  const std::vector<double> &values,
                  std::optional<std::string> units,
                  std::optional<std::array<double, 3>> vector = std::nullopt) {
  const hsize_t dims[1] = {values.size()};
  h5utils::H5Space space(H5Screate_simple(1, dims, nullptr));
  h5utils::H5Dataset dataset(H5Dcreate2(group, name, H5T_NATIVE_DOUBLE, space,
                                        H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT));
  ASSERT_GE(H5Dwrite(dataset, H5T_NATIVE_DOUBLE, H5S_ALL, H5S_ALL, H5P_DEFAULT,
                     values.data()),
            0)
      << "failed to write " << name;
  if (units) {
    write_string_attribute(dataset, "units", *units);
  }
  if (vector) {
    const hsize_t three[1] = {3};
    h5utils::H5Space vspace(H5Screate_simple(1, three, nullptr));
    h5utils::H5Attr attr(H5Acreate2(dataset, "vector", H5T_NATIVE_DOUBLE,
                                    vspace, H5P_DEFAULT, H5P_DEFAULT));
    ASSERT_GE(H5Awrite(attr, H5T_NATIVE_DOUBLE, vector->data()), 0)
        << "failed to write the vector attribute";
  }
}

void write_scalar(hid_t group, const char *name, double value,
                  std::optional<std::string> units) {
  write_values(group, name, {value}, std::move(units));
}

h5utils::H5Group make_group(hid_t parent, const char *name,
                            const char *nx_class) {
  h5utils::H5Group group(
      H5Gcreate2(parent, name, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT));
  write_string_attribute(group, "NX_class", nx_class);
  return group;
}

/// Which parts of the NXmx tree the fixture writes, so each test can leave
/// one out or change its units.
struct MasterOptions {
  std::optional<std::string> length_units = "m";
  std::string wavelength_units = "angstrom";
  double wavelength = 0.97623;
  bool distance_on_detector = true;
  bool trusted_range = true;
  bool mask = true;
  size_t modules = 1;
  size_t num_angles = NUM_ANGLES;
  bool omega_increment_set = false;
  bool omega_vector = true;
};

constexpr double PIXEL_SIZE_MM = 0.075;
constexpr double DISTANCE_MM = 200.0;
constexpr double BEAM_X_PX = 20.5;
constexpr double BEAM_Y_PX = 11.25;
constexpr double THICKNESS_MM = 0.45;
constexpr double OMEGA_START = 10.0;
constexpr double OMEGA_STEP = 0.1;

/// The mask value at a pixel: a bit field with a few pixels flagged.
uint32_t mask_value(size_t i) { return i % 7 == 0 ? (1u << (i % 5)) : 0u; }

/// Writes a master file with the NXmx paths the readers use. Lengths are
/// stored in `length_units` (metres by default), so the test checks the
/// unit conversion, not just the read.
std::filesystem::path write_master(const std::string &name,
                                   MasterOptions options = {}) {
  std::filesystem::path master_path = scratch_dir() / (name + ".nxs");
  std::filesystem::path mask_path = scratch_dir() / (name + "_meta.h5");

  // Lengths in the chosen unit; the file's own numbers follow from the
  // millimetre constants above.
  double length_scale = 1.0;
  if (options.length_units == "m") {
    length_scale = 1e-3;
  } else if (options.length_units == "um") {
    length_scale = 1e3;
  }

  h5utils::H5File file(
      H5Fcreate(master_path.c_str(), H5F_ACC_TRUNC, H5P_DEFAULT, H5P_DEFAULT));
  auto entry = make_group(file, "entry", "NXentry");
  auto instrument = make_group(entry, "instrument", "NXinstrument");
  auto detector = make_group(instrument, "detector", "NXdetector");
  write_scalar(detector, "x_pixel_size", PIXEL_SIZE_MM * length_scale,
               options.length_units);
  write_scalar(detector, "y_pixel_size", PIXEL_SIZE_MM * length_scale,
               options.length_units);
  write_scalar(detector, "beam_center_x", BEAM_X_PX, "pixels");
  write_scalar(detector, "beam_center_y", BEAM_Y_PX, "pixels");
  write_scalar(detector, "sensor_thickness", THICKNESS_MM * length_scale,
               options.length_units);
  if (options.distance_on_detector) {
    write_scalar(detector, "distance", DISTANCE_MM * length_scale,
                 options.length_units);
  } else {
    auto det_z = make_group(detector, "detector_z", "NXpositioner");
    write_scalar(det_z, "det_z", DISTANCE_MM, "mm");
  }
  if (options.trusted_range) {
    write_scalar(detector, "saturation_value", 65534, std::nullopt);
    write_scalar(detector, "underload_value", -1, std::nullopt);
  }
  for (size_t m = 0; m < options.modules; ++m) {
    make_group(detector, ("module" + std::to_string(m)).c_str(),
               "NXdetector_module");
  }

  // The mask lives in a separate file behind an external link, as DLS
  // masters store it.
  if (options.mask) {
    {
      h5utils::H5File meta(H5Fcreate(mask_path.c_str(), H5F_ACC_TRUNC,
                                     H5P_DEFAULT, H5P_DEFAULT));
      std::vector<uint32_t> values(SLOW * FAST);
      for (size_t i = 0; i < values.size(); ++i) {
        values[i] = mask_value(i);
      }
      const hsize_t dims[2] = {SLOW, FAST};
      h5utils::H5Space space(H5Screate_simple(2, dims, nullptr));
      h5utils::H5Dataset mask(H5Dcreate2(meta, "mask", H5T_NATIVE_UINT32, space,
                                         H5P_DEFAULT, H5P_DEFAULT,
                                         H5P_DEFAULT));
      H5Dwrite(mask, H5T_NATIVE_UINT32, H5S_ALL, H5S_ALL, H5P_DEFAULT,
               values.data());
    }
    H5Lcreate_external(mask_path.filename().c_str(), "/mask", detector,
                       "pixel_mask", H5P_DEFAULT, H5P_DEFAULT);
  }

  auto beam = make_group(instrument, "beam", "NXbeam");
  write_scalar(beam, "incident_wavelength", options.wavelength,
               options.wavelength_units);

  auto sample = make_group(entry, "sample", "NXsample");
  auto sample_omega = make_group(sample, "sample_omega", "NXtransformations");
  std::vector<double> angles(options.num_angles);
  for (size_t i = 0; i < angles.size(); ++i) {
    angles[i] = OMEGA_START + i * OMEGA_STEP;
  }
  write_values(sample_omega, "omega", angles, "deg",
               options.omega_vector
                   ? std::optional(std::array<double, 3>{-1.0, 0.0, 0.0})
                   : std::nullopt);
  if (options.omega_increment_set) {
    write_scalar(sample_omega, "omega_increment_set", 2 * OMEGA_STEP, "deg");
  }
  return master_path;
}

h5utils::H5File open_master(const std::filesystem::path &path) {
  return h5utils::H5File(H5Fopen(path.c_str(), H5F_ACC_RDONLY, H5P_DEFAULT));
}

} // namespace

// Lengths stored in metres come out in millimetres, the beam centre
// places the origin, and {slow, fast} becomes Panel's {fast, slow}.
TEST(NxmxTest, PanelIsBuiltInMillimetresFromMetreUnits) {
  auto master = open_master(write_master("panel_metres"));
  Panel panel =
      dx2::nxmx::read_panel(master, FrameShape{SLOW, FAST}, PixelType::UInt16);

  auto pixel_size = panel.get_pixel_size();
  EXPECT_DOUBLE_EQ(pixel_size[0], PIXEL_SIZE_MM)
      << "x_pixel_size in metres was not scaled to mm";
  EXPECT_DOUBLE_EQ(pixel_size[1], PIXEL_SIZE_MM)
      << "y_pixel_size in metres was not scaled to mm";
  EXPECT_EQ(panel.get_image_size(), (std::array<int, 2>{FAST, SLOW}))
      << "image size must be {fast, slow}";
  EXPECT_DOUBLE_EQ(panel.get_thickness(), THICKNESS_MM)
      << "sensor_thickness was not scaled to mm";

  Vector3d origin = panel.get_origin();
  EXPECT_DOUBLE_EQ(origin[0], -BEAM_X_PX * PIXEL_SIZE_MM)
      << "beam centre x did not set the origin along the fast axis";
  EXPECT_DOUBLE_EQ(origin[1], BEAM_Y_PX * PIXEL_SIZE_MM)
      << "beam centre y did not set the origin along the -y slow axis";
  EXPECT_DOUBLE_EQ(origin[2], -DISTANCE_MM)
      << "distance in metres was not scaled to mm";

  EXPECT_EQ(panel.get_trusted_range(), (std::array<double, 2>{-1.0, 65534.0}))
      << "trusted range must be [underload_value, saturation_value]";
}

// Masters that record the distance on the detector_z axis rather than on
// the detector group are read the same way.
TEST(NxmxTest, DistanceFallsBackToTheDetectorZAxis) {
  auto master =
      open_master(write_master("panel_det_z", {.distance_on_detector = false}));
  Panel panel =
      dx2::nxmx::read_panel(master, FrameShape{SLOW, FAST}, PixelType::UInt16);
  EXPECT_DOUBLE_EQ(panel.get_origin()[2], -DISTANCE_MM)
      << "detector_z/det_z was not used for the distance";
}

// Without saturation or underload values the trusted range is whatever the
// pixel type can hold, so a uint16 frame trusts 0 to 65535.
TEST(NxmxTest, TrustedRangeDefaultsToThePixelTypeRange) {
  auto master =
      open_master(write_master("panel_no_range", {.trusted_range = false}));
  Panel panel =
      dx2::nxmx::read_panel(master, FrameShape{SLOW, FAST}, PixelType::UInt16);
  EXPECT_EQ(panel.get_trusted_range(), (std::array<double, 2>{0.0, 65535.0}))
      << "default trusted range must be the uint16 limits";
  Panel signed_panel =
      dx2::nxmx::read_panel(master, FrameShape{SLOW, FAST}, PixelType::Int32);
  EXPECT_EQ(signed_panel.get_trusted_range()[0], -2147483648.0)
      << "default lower bound must be the int32 minimum";
}

// Units the reader does not know must fail loudly rather than pass the
// raw number through, while a quantity with no units attribute is taken as
// already in dx2's convention.
TEST(NxmxTest, UnknownUnitsAreRefusedAndMissingUnitsAreTakenAsIs) {
  auto furlongs =
      open_master(write_master("panel_furlongs", {.length_units = "furlong"}));
  EXPECT_THROW(dx2::nxmx::read_panel(furlongs, FrameShape{SLOW, FAST},
                                     PixelType::UInt16),
               std::runtime_error)
      << "a length in furlongs must be refused";

  auto unitless = open_master(
      write_master("panel_no_units", {.length_units = std::nullopt}));
  Panel panel = dx2::nxmx::read_panel(unitless, FrameShape{SLOW, FAST},
                                      PixelType::UInt16);
  EXPECT_DOUBLE_EQ(panel.get_pixel_size()[0], PIXEL_SIZE_MM)
      << "a unitless pixel size must be read as mm";
}

// A single Panel cannot describe a multi-module detector without the
// module offsets, so two modules are refused.
TEST(NxmxTest, MoreThanOneModuleIsRefused) {
  auto master = open_master(write_master("two_modules", {.modules = 2}));
  EXPECT_THROW(
      dx2::nxmx::read_panel(master, FrameShape{SLOW, FAST}, PixelType::UInt16),
      std::runtime_error)
      << "a two-module detector must be refused";
}

// The wavelength is read in Angstrom and converted from a photon energy.
TEST(NxmxTest, BeamWavelengthConvertsFromEnergy) {
  auto master = open_master(write_master("beam_angstrom"));
  EXPECT_DOUBLE_EQ(dx2::nxmx::read_beam(master).get_wavelength(), 0.97623)
      << "wavelength in Angstrom must be read as is";

  auto energy_master = open_master(write_master(
      "beam_kev", {.wavelength_units = "keV", .wavelength = 12.4}));
  EXPECT_NEAR(dx2::nxmx::read_beam(energy_master).get_wavelength(),
              12398.419843320026 / 12400.0, 1e-12)
      << "12.4 keV must convert to just under 1 Angstrom";
}

// The scan takes its start from the first angle, its width from the
// difference of the first two, and its length from the number of angles.
TEST(NxmxTest, ScanTakesStartWidthAndCountFromOmega) {
  auto master = open_master(write_master("scan"));
  Scan scan = dx2::nxmx::read_scan(master);
  EXPECT_EQ(scan.get_image_range(), (std::array<int, 2>{1, NUM_ANGLES}))
      << "image range must run from 1 to the number of angles";
  auto oscillation = scan.get_oscillation();
  EXPECT_DOUBLE_EQ(oscillation[0], OMEGA_START)
      << "oscillation start must be the first omega";
  EXPECT_NEAR(oscillation[1], OMEGA_STEP, 1e-12)
      << "oscillation width must be the omega step";
}

// When the file records the commanded step it wins over the measured
// difference; a single angle is a still with zero width.
TEST(NxmxTest, ScanWidthPrefersTheRecordedIncrement) {
  auto master = open_master(
      write_master("scan_increment", {.omega_increment_set = true}));
  EXPECT_NEAR(dx2::nxmx::read_scan(master).get_oscillation()[1], 2 * OMEGA_STEP,
              1e-12)
      << "omega_increment_set must set the width";

  auto still = open_master(write_master("scan_still", {.num_angles = 1}));
  Scan scan = dx2::nxmx::read_scan(still);
  EXPECT_EQ(scan.get_image_range(), (std::array<int, 2>{1, 1}))
      << "a single angle is one image";
  EXPECT_DOUBLE_EQ(scan.get_oscillation()[1], 0.0)
      << "a single angle has no oscillation width";
}

// The omega vector (-1, 0, 0) in McStas coordinates is the imgCIF +x axis
// DIALS expects for a horizontal goniometer.
TEST(NxmxTest, GoniometerAxisIsMappedFromMcStasToImgCif) {
  auto master = open_master(write_master("goniometer"));
  Vector3d axis = dx2::nxmx::read_goniometer(master).get_rotation_axis();
  EXPECT_DOUBLE_EQ(axis[0], 1.0) << "McStas -x must map to imgCIF +x";
  EXPECT_DOUBLE_EQ(axis[1], 0.0) << "y must be unchanged";
  EXPECT_DOUBLE_EQ(axis[2], 0.0) << "z must be unchanged for this axis";
}

// Without a vector attribute the axis defaults to imgCIF +x directly; the
// default is already in dx2's frame and must not go through the mapping.
TEST(NxmxTest, GoniometerWithoutAVectorDefaultsToImgCifPlusX) {
  auto master = open_master(
      write_master("goniometer_no_vector", {.omega_vector = false}));
  Vector3d axis = dx2::nxmx::read_goniometer(master).get_rotation_axis();
  EXPECT_DOUBLE_EQ(axis[0], 1.0) << "the default axis must be imgCIF +x";
  EXPECT_DOUBLE_EQ(axis[1], 0.0) << "y must be zero";
  EXPECT_DOUBLE_EQ(axis[2], 0.0) << "z must be zero";
}

// The mask behind the external link is read in its stored type with the
// bit field intact; a master without a mask gives nullopt.
TEST(NxmxTest, PixelMaskIsReadThroughTheExternalLink) {
  auto master = open_master(write_master("mask"));
  auto mask = dx2::nxmx::read_pixel_mask(master);
  ASSERT_TRUE(mask.has_value()) << "the linked mask was not found";
  EXPECT_EQ(mask->type(), PixelType::UInt32)
      << "the mask must keep its stored pixel type";
  EXPECT_EQ(mask->shape(), (FrameShape{SLOW, FAST}))
      << "the mask shape must match the dataset";
  auto values = mask->view().as<uint32_t>();
  for (size_t i = 0; i < values.size(); ++i) {
    ASSERT_EQ(values[i], mask_value(i)) << "mask bit field differs at " << i;
  }

  auto no_mask = open_master(write_master("no_mask", {.mask = false}));
  EXPECT_FALSE(dx2::nxmx::read_pixel_mask(no_mask).has_value())
      << "a master without pixel_mask must give nullopt";
}
