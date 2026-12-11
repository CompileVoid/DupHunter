#include "duphunter/path_utf8.h"

#include <filesystem>

namespace duphunter {

std::string to_utf8(const std::filesystem::path &p) {
#ifdef _WIN32
  const auto u8 = p.u8string();
  return std::string(u8.begin(), u8.end());
#else
  return p.string();
#endif
}

std::filesystem::path from_utf8(std::string_view utf8) {
#ifdef _WIN32
  return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
#else
  return std::filesystem::path(std::string(utf8));
#endif
}
} // namespace duphunter
