#pragma once
#include <dx2/profile.hpp>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace profile_io {

Profile from_json(const json &profile_data);
json to_json(const Profile &profile);

} // namespace profile_io
