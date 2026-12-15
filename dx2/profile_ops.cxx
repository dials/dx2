
#include <dx2/profile.hpp>
#include <dx2/profile_ops.hpp>
#include <stdexcept>
#include <variant>

namespace profile_ops {

GaussianRSProfile &require_gaussianrs(Profile &profile) {
  if (auto *p = std::get_if<GaussianRSProfile>(&profile)) {
    return *p;
  }
  throw std::invalid_argument("Profile must be gaussianrs");
}

const GaussianRSProfile &require_gaussianrs(const Profile &profile) {
  if (auto *p = std::get_if<GaussianRSProfile>(&profile)) {
    return *p;
  }
  throw std::invalid_argument("Profile must be gaussianrs");
}

EllipsoidProfileS6 &require_ellipsoids6(Profile &profile) {
  if (auto *p = std::get_if<EllipsoidProfileS6>(&profile)) {
    return *p;
  }
  throw std::invalid_argument("Profile must be ellipsoids6");
}

const EllipsoidProfileS6 &require_ellipsoids6(const Profile &profile) {
  if (auto *p = std::get_if<EllipsoidProfileS6>(&profile)) {
    return *p;
  }
  throw std::invalid_argument("Profile must be ellipsoids6");
}

} // namespace profile_ops
