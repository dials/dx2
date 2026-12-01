/**
 * @file nxmx.hpp
 * @brief Reads the experiment geometry out of a NeXus master file.
 *
 * A NeXus master holds the detector geometry, beam and rotation scan
 * beside the frames. The ImageSource reads the frames and nothing else,
 * so this file is where the rest of the master becomes dx2 models: a
 * Panel, a MonochromaticBeam, a Scan, a Goniometer and the pixel mask,
 * the same classes dx2 builds from a DIALS experiment file. A consumer
 * then processes a NeXus dataset without knowing where its models came
 * from.
 *
 * NXmx records each quantity with a `units` attribute and the models want
 * fixed units (mm, Angstrom, degrees, pixels), so every read converts by
 * that attribute. Unknown units throw rather than pass a number through
 * in the wrong unit; a missing attribute is taken as dx2's unit, which
 * keeps older files readable. Axis vectors are in the NeXus McStas frame
 * (y up, z along the beam) and are mapped to imgCIF (y up, z towards the
 * source) by negating z and, to keep the frame right-handed, x; this is
 * the MCSTAS_TO_IMGCIF matrix in dxtbx's src/dxtbx/nexus/__init__.py.
 *
 * The readers assume a single NXdetector_module and refuse more; module
 * offsets and the depends_on chain are not read.
 */

#pragma once

#include "dx2/beam.hpp"
#include "dx2/detector.hpp"
#include "dx2/goniometer.hpp"
#include "dx2/image/frame.hpp"
#include "dx2/scan.hpp"
#include <hdf5.h>
#include <optional>

namespace dx2::nxmx {

/**
 * @brief One panel from /entry/instrument/detector, fast +x and slow -y.
 *
 * The distance is `distance` or detector_z/det_z. The trusted range is
 * [underload_value, saturation_value], each bound defaulting to the pixel
 * type's limit when absent.
 *
 * @param image_size The frame shape as {slow, fast}, from the ImageSource.
 * @throws std::runtime_error on a missing dataset, unknown units or more
 * than one module.
 */
Panel read_panel(hid_t master, FrameShape image_size, PixelType pixel_type);

/// The beam from incident_wavelength, given as a wavelength or an energy.
MonochromaticBeam read_beam(hid_t master);

/**
 * @brief The scan from /entry/sample/sample_omega/omega: images 1..N, start
 * at the first angle, width from omega_increment_set or the first step.
 */
Scan read_scan(hid_t master);

/// A single-axis goniometer about omega's `vector` attribute, in imgCIF.
Goniometer read_goniometer(hid_t master);

/**
 * @brief The pixel_mask bit field in its stored type; zero is a good pixel.
 * @return nullopt when the dataset or its link target does not exist.
 */
std::optional<Frame> read_pixel_mask(hid_t master);

} // namespace dx2::nxmx
