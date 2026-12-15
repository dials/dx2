#pragma once
#include <array>
#include <nlohmann/json.hpp>
#include <variant>
#include <Eigen/Core>

using json = nlohmann::json;
using Vector6d = Eigen::Matrix<double, 6, 1>;

class ProfileBase {

public:
    ProfileBase() = default;
};

class GaussianRSProfile : public ProfileBase {

public:
    GaussianRSProfile(double sigma_b, double sigma_m, double n_sigma);
    GaussianRSProfile(const json &profile_data);
    json to_json() const;
    double get_sigma_b() const {return sigma_b_;}
    double get_sigma_m() const {return sigma_m_;}
    double get_n_sigma() const {return n_sigma_;}
private:
    double sigma_b_ = 0;
    double sigma_m_ = 0;
    double n_sigma_ = 0;
};

class EllipsoidProfileS6 : public ProfileBase {

/*
The 'Simple6' Ellipsoid profile model
*/

public:
    EllipsoidProfileS6(const Vector6d params);
    EllipsoidProfileS6(const json &profile_data);
    Vector6d get_params() const {return parameters_;}
    json to_json() const;
private:
    Vector6d parameters_;
};

using Profile = std::variant<GaussianRSProfile, EllipsoidProfileS6>;
