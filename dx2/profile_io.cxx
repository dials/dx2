#include <dx2/profile_io.hpp>

namespace profile_io {

json to_json(const Profile &profile) {
  return std::visit([](const auto &p) { return p.to_json(); }, profile);
}

Profile from_json(const json &profile_data) {
  std::string type = profile_data["__id__"];

  if (type == "gaussian_rs") {
    return GaussianRSProfile(profile_data);
  } else if (type == "ellipsoid") {
    if (profile_data[type].find("parameterisation") !=
        profile_data[type].end()) {
      if (profile_data[type]["parameterisation"] == "simple6") {
        return EllipsoidProfileS6(profile_data);
      }
    }
    throw std::runtime_error(
        "Ellipsoid profile model, only simple6 parameterisation supported");
  } else {
    throw std::runtime_error("Unknown profile id: " + type);
  }
}

} // namespace profile_io
