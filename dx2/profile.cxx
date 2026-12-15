#include <array>
#include <dx2/profile.hpp>
#include <nlohmann/json.hpp>
#include <variant>

using Matrix3d = Eigen::Matrix3d;

GaussianRSProfile::GaussianRSProfile(double sigma_b, double sigma_m,
                                     double n_sigma)
    : sigma_b_(sigma_b), sigma_m_(sigma_m), n_sigma_(n_sigma) {}

GaussianRSProfile::GaussianRSProfile(const json &profile_data) {
  if (profile_data.find("n_sigma") != profile_data.end()) {
    n_sigma_ = profile_data["n_sigma"];
  }
  if (profile_data.find("sigma_b") != profile_data.end()) {
    sigma_b_ = profile_data["sigma_b"];
  }
  if (profile_data.find("sigma_m") != profile_data.end()) {
    sigma_m_ = profile_data["sigma_m"];
  }
}

json GaussianRSProfile::to_json() const {
  json profile_data = {{"__id__", "gaussian_rs"}};
  profile_data["n_sigma"] = n_sigma_;
  profile_data["sigma_b"] = sigma_b_;
  profile_data["sigma_m"] = sigma_m_;
  return profile_data;
}

EllipsoidProfileS6::EllipsoidProfileS6(const Vector6d params)
    : parameters_(params) {}

EllipsoidProfileS6::EllipsoidProfileS6(const json &profile_data) {
  if (profile_data.find("parameters") != profile_data.end()) {
    std::vector<double> p = profile_data["parameters"];
    if (p.size() != 6) {
      throw std::runtime_error("Parameter vector size != 6");
    }
    parameters_ = Vector6d{p[0], p[1], p[2], p[3], p[4], p[5]};
  }
}

json EllipsoidProfileS6::to_json() const {
  std::vector<double> p;
  for (std::size_t i = 0; i < 6; ++i) {
    p.push_back(parameters_[i]);
  }
  Matrix3d M;
  M << p[0], 0.0, 0.0, p[1], p[2], 0.0, p[3], p[4], p[5];
  const Matrix3d s = M * M.transpose();
  json profile_data = {{"__id__", "ellipsoid"}};
  profile_data["parameterisation"] = "simple6";
  profile_data["parameters"] = p;
  profile_data["sigma"] = {{s(0, 0), s(0, 1), s(0, 2)},
                           {s(1, 0), s(1, 1), s(1, 2)},
                           {s(2, 0), s(2, 1), s(2, 2)}};
  return profile_data;
}
