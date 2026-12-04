#include "dx2/nxmx.hpp"
#include "dx2/h5/h5dispatch.hpp"
#include "dx2/h5/h5read.hpp"
#include "dx2/h5/h5utils.hpp"
#include <array>
#include <cmath>
#include <fmt/format.h>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace dx2::nxmx {

using h5utils::H5Attr;
using h5utils::H5Dataset;
using h5utils::H5ErrorSilencer;
using h5utils::H5Space;
using h5utils::H5Type;

namespace {

constexpr const char *detector_path = "/entry/instrument/detector";
constexpr const char *beam_path = "/entry/instrument/beam";
constexpr const char *omega_path = "/entry/sample/sample_omega/omega";

/// hc in eV Angstrom, so wavelength = hc / E for a photon energy E in eV.
constexpr double HC_EV_ANGSTROM = 12398.419843320026;

/// A dataset's values converted to double, with its units attribute.
struct Quantity {
  std::vector<double> values;
  std::optional<std::string> units;
  std::string path;

  double scalar() const {
    if (values.empty()) {
      throw std::runtime_error(fmt::format("{} holds no values", path));
    }
    return values.front();
  }
};

/// Reads a string attribute of either fixed or variable length. Returns
/// nullopt when the attribute does not exist.
std::optional<std::string> read_string_attribute(hid_t object,
                                                 const char *name) {
  if (H5Aexists(object, name) <= 0) {
    return std::nullopt;
  }
  H5Attr attr(H5Aopen(object, name, H5P_DEFAULT));
  H5Type type(H5Aget_type(attr));
  if (H5Tget_class(type) != H5T_STRING) {
    throw std::runtime_error(fmt::format("attribute {} is not a string", name));
  }
  if (H5Tis_variable_str(type) > 0) {
    H5Type memory(H5Tcopy(H5T_C_S1));
    H5Tset_size(memory, H5T_VARIABLE);
    H5Tset_cset(memory, H5Tget_cset(type));
    char *text = nullptr;
    if (H5Aread(attr, memory, &text) < 0) {
      throw std::runtime_error(
          fmt::format("failed to read attribute {}", name));
    }
    std::string result(text ? text : "");
    H5free_memory(text);
    return result;
  }
  std::string buffer(H5Tget_size(type), '\0');
  if (H5Aread(attr, type, buffer.data()) < 0) {
    throw std::runtime_error(fmt::format("failed to read attribute {}", name));
  }
  // A fixed-length string is padded to its declared size.
  return buffer.substr(0, buffer.find('\0'));
}

/// Opens a dataset quietly; nullopt when it, or the file an external link
/// points into, does not exist.
std::optional<H5Dataset> open_optional(hid_t master, std::string_view path) {
  H5ErrorSilencer silence;
  H5Dataset dataset(H5Dopen2(master, std::string(path).c_str(), H5P_DEFAULT));
  if (!dataset) {
    return std::nullopt;
  }
  return dataset;
}

/// Reads a numeric dataset of any shape as doubles, with its units.
std::optional<Quantity> read_optional(hid_t master, std::string_view path) {
  auto dataset = open_optional(master, path);
  if (!dataset) {
    return std::nullopt;
  }
  H5Space space(H5Dget_space(*dataset));
  hssize_t count = H5Sget_simple_extent_npoints(space);
  if (count < 0) {
    throw std::runtime_error(fmt::format("cannot read the extent of {}", path));
  }
  Quantity quantity{std::vector<double>(static_cast<size_t>(count)),
                    read_string_attribute(*dataset, "units"),
                    std::string(path)};
  // HDF5 converts the stored type to double on read, so integer and
  // single-precision datasets are accepted alike.
  if (count > 0 && H5Dread(*dataset, H5T_NATIVE_DOUBLE, H5S_ALL, H5S_ALL,
                           H5P_DEFAULT, quantity.values.data()) < 0) {
    throw std::runtime_error(fmt::format("{} is not numeric", path));
  }
  return quantity;
}

Quantity read_required(hid_t master, std::string_view path) {
  auto quantity = read_optional(master, path);
  if (!quantity) {
    throw std::runtime_error(fmt::format("{} is missing", path));
  }
  return *quantity;
}

bool is_one_of(std::string_view units,
               std::initializer_list<std::string_view> names) {
  for (auto name : names) {
    if (units == name) {
      return true;
    }
  }
  return false;
}

[[noreturn]] void refuse_units(const Quantity &quantity) {
  throw std::runtime_error(fmt::format("{} has unrecognised units \"{}\"",
                                       quantity.path, *quantity.units));
}

/// A length in millimetres. Accepts m, cm, mm, um and micron.
double to_mm(const Quantity &quantity) {
  double value = quantity.scalar();
  if (!quantity.units ||
      is_one_of(*quantity.units, {"mm", "millimeter", "millimetre"})) {
    return value;
  }
  if (is_one_of(*quantity.units, {"m", "meter", "metre"})) {
    return value * 1e3;
  }
  if (is_one_of(*quantity.units, {"cm", "centimeter", "centimetre"})) {
    return value * 10.0;
  }
  if (is_one_of(*quantity.units,
                {"um", "micron", "micrometer", "micrometre"})) {
    return value * 1e-3;
  }
  refuse_units(quantity);
}

/// A wavelength in Angstrom. Accepts a length (angstrom, nm, m) or a
/// photon energy (eV, keV).
double to_angstrom(const Quantity &quantity) {
  double value = quantity.scalar();
  if (!quantity.units ||
      is_one_of(*quantity.units, {"angstrom", "Angstrom", "A", "Å"})) {
    return value;
  }
  if (is_one_of(*quantity.units, {"nm", "nanometer", "nanometre"})) {
    return value * 10.0;
  }
  if (is_one_of(*quantity.units, {"m", "meter", "metre"})) {
    return value * 1e10;
  }
  if (is_one_of(*quantity.units, {"eV"})) {
    return HC_EV_ANGSTROM / value;
  }
  if (is_one_of(*quantity.units, {"keV"})) {
    return HC_EV_ANGSTROM / (value * 1e3);
  }
  refuse_units(quantity);
}

/// The factor taking the quantity's angles to degrees.
double degrees_per_unit(const Quantity &quantity) {
  if (!quantity.units ||
      is_one_of(*quantity.units, {"deg", "degree", "degrees"})) {
    return 1.0;
  }
  if (is_one_of(*quantity.units, {"rad", "radian", "radians"})) {
    return 180.0 / M_PI;
  }
  refuse_units(quantity);
}

/// A beam centre coordinate in pixels, the only unit NXmx allows for it.
double to_pixels(const Quantity &quantity) {
  double value = quantity.scalar();
  if (!quantity.units || is_one_of(*quantity.units, {"pixels", "pixel"})) {
    return value;
  }
  refuse_units(quantity);
}

/// Maps a vector from the NeXus McStas frame to the imgCIF frame DIALS
/// uses: both have y up, and x and z point the opposite way.
Vector3d mcstas_to_imgcif(const std::array<double, 3> &v) {
  return {-v[0], v[1], -v[2]};
}

/// The lowest and highest value the pixel type can hold.
std::array<double, 2> pixel_type_range(PixelType type) {
  return visit_pixel_type(type, [](auto tag) {
    using T = typename decltype(tag)::type;
    return std::array<double, 2>{
        static_cast<double>(std::numeric_limits<T>::lowest()),
        static_cast<double>(std::numeric_limits<T>::max())};
  });
}

/// The number of NXdetector_module groups directly under the detector.
size_t count_modules(hid_t master) {
  h5utils::H5Group detector(H5Gopen2(master, detector_path, H5P_DEFAULT));
  if (!detector) {
    throw std::runtime_error(fmt::format("{} is missing", detector_path));
  }
  size_t modules = 0;
  for (const auto &name : list_link_names(detector)) {
    H5O_info2_t info;
    if (H5Oget_info_by_name3(detector, name.c_str(), &info, H5O_INFO_BASIC,
                             H5P_DEFAULT) < 0 ||
        info.type != H5O_TYPE_GROUP) {
      continue;
    }
    h5utils::H5Group group(H5Gopen2(detector, name.c_str(), H5P_DEFAULT));
    if (read_string_attribute(group, "NX_class") == "NXdetector_module") {
      ++modules;
    }
  }
  return modules;
}

} // namespace

Panel read_panel(hid_t master, FrameShape image_size, PixelType pixel_type) {
  // A Panel describes one flat module; a detector built from several
  // cannot be reduced to it without the module offsets.
  if (size_t modules = count_modules(master); modules > 1) {
    throw std::runtime_error(fmt::format(
        "{} has {} detector modules; only a single-module detector is "
        "supported",
        detector_path, modules));
  }
  const std::string detector(detector_path);

  // Geometry, each scaled to millimetres or pixels by its units attribute.
  // Panel takes {fast, slow} ordering where the frame shape is {slow, fast}.
  std::array<double, 2> pixel_size{
      to_mm(read_required(master, detector + "/x_pixel_size")),
      to_mm(read_required(master, detector + "/y_pixel_size"))};
  std::array<double, 2> beam_center{
      to_pixels(read_required(master, detector + "/beam_center_x")),
      to_pixels(read_required(master, detector + "/beam_center_y"))};
  std::array<int, 2> size{static_cast<int>(image_size[1]),
                          static_cast<int>(image_size[0])};

  // The distance lives on the detector group in most files and on the
  // detector_z translation axis in others.
  double distance;
  if (auto direct = read_optional(master, detector + "/distance")) {
    distance = to_mm(*direct);
  } else {
    distance = to_mm(read_required(master, detector + "/detector_z/det_z"));
  }

  double thickness = 0.0;
  if (auto t = read_optional(master, detector + "/sensor_thickness")) {
    thickness = to_mm(*t);
  }

  Panel panel(distance, beam_center, pixel_size, size, "x", "-y", thickness);

  // The trusted range in counts; either bound falls back to the pixel
  // type's own limit when the file does not state it.
  std::array<double, 2> trusted = pixel_type_range(pixel_type);
  if (auto underload = read_optional(master, detector + "/underload_value")) {
    trusted[0] = underload->scalar();
  }
  if (auto saturation = read_optional(master, detector + "/saturation_value")) {
    trusted[1] = saturation->scalar();
  }
  panel.set_trusted_range(trusted);
  return panel;
}

MonochromaticBeam read_beam(hid_t master) {
  return MonochromaticBeam(to_angstrom(
      read_required(master, std::string(beam_path) + "/incident_wavelength")));
}

Scan read_scan(hid_t master) {
  Quantity omega = read_required(master, omega_path);
  double scale = degrees_per_unit(omega);
  if (omega.values.empty()) {
    throw std::runtime_error(fmt::format("{} holds no angles", omega_path));
  }
  double start = omega.values.front() * scale;

  // The step comes from the setpoint when recorded, else from the first
  // two angles. A single angle is a still image with no oscillation.
  double width = 0.0;
  if (auto increment = read_optional(
          master, "/entry/sample/sample_omega/omega_increment_set")) {
    width = increment->scalar() * degrees_per_unit(*increment);
  } else if (omega.values.size() > 1) {
    width = (omega.values[1] - omega.values[0]) * scale;
  }
  return Scan({1, static_cast<int>(omega.values.size())}, {start, width});
}

Goniometer read_goniometer(hid_t master) {
  auto dataset = open_optional(master, omega_path);
  if (!dataset) {
    throw std::runtime_error(fmt::format("{} is missing", omega_path));
  }
  // The rotation axis is the omega dataset's vector attribute, in McStas
  // coordinates. Without one the axis is imgCIF +x, the DLS convention,
  // and takes no mapping. The first angle is the goniometer setting.
  Vector3d axis{1.0, 0.0, 0.0};
  if (H5Aexists(*dataset, "vector") > 0) {
    H5Attr attr(H5Aopen(*dataset, "vector", H5P_DEFAULT));
    H5Space space(H5Aget_space(attr));
    std::array<double, 3> mcstas{};
    if (H5Sget_simple_extent_npoints(space) != 3 ||
        H5Aread(attr, H5T_NATIVE_DOUBLE, mcstas.data()) < 0) {
      throw std::runtime_error(fmt::format(
          "{} has a vector attribute that is not three numbers", omega_path));
    }
    axis = mcstas_to_imgcif(mcstas);
  }
  Quantity omega = read_required(master, omega_path);
  double angle = omega.values.empty()
                     ? 0.0
                     : omega.values.front() * degrees_per_unit(omega);
  return Goniometer({axis}, {angle}, {"omega"}, 0);
}

std::optional<Frame> read_pixel_mask(hid_t master) {
  auto dataset =
      open_optional(master, std::string(detector_path) + "/pixel_mask");
  if (!dataset) {
    return std::nullopt;
  }
  H5Space space(H5Dget_space(*dataset));
  if (H5Sget_simple_extent_ndims(space) != 2) {
    throw std::runtime_error("the pixel mask is not a 2-D dataset");
  }
  hsize_t dims[2];
  H5Sget_simple_extent_dims(space, dims, nullptr);
  PixelType type = pixel_type_from_h5(*dataset);
  Frame mask(type, FrameShape{dims[0], dims[1]});
  // Read in the frame's own type so no conversion changes the bit field.
  herr_t status = visit_pixel_type(type, [&](auto tag) {
    using T = typename decltype(tag)::type;
    H5Type memory = h5dispatch::H5TypeTraits<T>::make();
    return H5Dread(*dataset, memory, H5S_ALL, H5S_ALL, H5P_DEFAULT,
                   mask.bytes().data());
  });
  if (status < 0) {
    throw std::runtime_error("failed to read the pixel mask");
  }
  return mask;
}

} // namespace dx2::nxmx
