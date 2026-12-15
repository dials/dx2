#pragma once
#include "dx2/profile.hpp"

namespace profile_ops {

// constraints
GaussianRSProfile &require_gaussianrs(Profile &);
const GaussianRSProfile &require_gaussianrs(const Profile &);
EllipsoidProfileS6 &require_ellipsoids6(Profile &);
const EllipsoidProfileS6 &require_ellipsoids6(const Profile &);

} // namespace profile_ops
