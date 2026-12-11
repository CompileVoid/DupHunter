#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace duphunter {

std::string to_utf8(const std::filesystem::path &p);

std::filesystem::path from_utf8(std::string_view utf8);

} // namespace duphunter