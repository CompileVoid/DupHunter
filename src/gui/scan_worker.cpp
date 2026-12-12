#include "scan_worker.h"
#include "duphunter/file_cache.h"
#include "duphunter/file_ops.h"

#include <filesystem>
#include <optional>
#include <vector>

namespace duphunter {

ScanWorker::ScanWorker(QObject *parent) : QObject(parent) {}

void ScanWorker::startScan(const QString &rootPath, const QString &cachePath) {
  cancel_requested_ = false;

  try {
    emit scanStarted();
    emit statusChanged("Scanning files...");

    ScanOptions scan_opts;
    scan_opts.root_path = std::filesystem::path(rootPath.toStdWString());

    auto scan_result = scan_directory(scan_opts);

    if (cancel_requested_) {
      emit statusChanged("Scan cancelled");
      return;
    }

    emit statusChanged(QString("Found %1 files, deduplicating...")
                           .arg(scan_result.files.size()));

    DeduplicationOptions dedup_opts;
    std::optional<FileCache> cache;

    if (!cachePath.isEmpty()) {
      try {
        cache.emplace(std::filesystem::path(cachePath.toStdWString()));
        dedup_opts.cache = &*cache;
      } catch (const std::exception &e) {
        emit statusChanged(QString("Cache error: %1. Continuing without cache.")
                               .arg(e.what()));
      }
    }

    auto result = find_duplicates(scan_result, dedup_opts);

    if (cancel_requested_) {
      emit statusChanged("Scan cancelled");
      return;
    }

    emit statusChanged(
        QString("Found %1 duplicate groups").arg(result.groups.size()));
    emit scanFinished(result);

  } catch (const std::exception &e) {
    emit errorOccurred(QString::fromStdString(e.what()));
  }
}

void ScanWorker::requestCancel() { cancel_requested_ = true; }

void ScanWorker::deleteFiles(const QStringList &paths) {
  std::vector<std::filesystem::path> native;
  native.reserve(static_cast<std::size_t>(paths.size()));
  for (const QString &s : paths) {
#ifdef _WIN32
    native.emplace_back(s.toStdWString());
#else
    native.emplace_back(s.toStdString());
#endif
  }
  const DeleteReport report = delete_files(native);
  emit deletionFinished(report.deleted, report.failed);
}

} // namespace duphunter