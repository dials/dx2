#pragma once
#include <array>
#include <nlohmann/json.hpp>
#include <variant>

using json = nlohmann::json;


class ProfileBase {

public:
    ProfileBase() = default;
    
}

class GaussianRSProfile : public ProfileBase {

public:
    GaussianRSProfile(double sigma_b, double sigma_m, double n_sigma);
    GaussianRSProfile(const json &profile_data);
    json to_json() const;
    double get_sigma_b() const;
    double get_sigma_m() const;
    double get_n_sigma() const;
private:
    double sigma_b_;
    double sigma_m_;
    double n_sigma;
}

class EllipsoidProfile : public ProfileBase {

public:
    EllipsoidProfile();
    EllipsoidProfile(const json &profile_data);
    json to_json() const;
private:
    std::vector<double> parameters;
}

using Profile = std::variant<GaussianRSProfile, EllipsoidProfile>;