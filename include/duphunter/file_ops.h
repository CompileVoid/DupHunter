#pragma once

#include <filesystem>
#include <vector>

namespace duphunter {

struct DeleteReport {
  int deleted = 0;
  int failed = 0;
  std::vector<std::filesystem::path> failures;
};

DeleteReport delete_files(const std::vector<std::filesystem::path>& paths);

}  // namespace duphunter