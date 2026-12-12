#include "duphunter/file_ops.h"

#include <filesystem>

namespace duphunter {

DeleteReport delete_files(const std::vector<std::filesystem::path> &paths) {
  DeleteReport report;
  for (const auto &p : paths) {
    std::error_code ec;
    const bool removed = std::filesystem::remove(p, ec);
    if (removed && !ec) {
      ++report.deleted;
    } else {
      ++report.failed;
      report.failures.push_back(p);
    }
  }
  return report;
}
} // namespace duphunter