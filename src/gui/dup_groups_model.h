#pragma once

#include <QAbstractTableModel>
#include <QString>

#include <cstdint>
#include <filesystem>
#include <vector>

#include "duphunter/deduplication.h"

namespace duphunter {

QString toQString(const std::filesystem::path &path);

struct DuplicateRow {
  int group = 0;
  bool is_keep = false;
  std::filesystem::path path;
  std::uintmax_t size_bytes = 0;
};

class DupGroupsModel : public QAbstractTableModel {
  Q_OBJECT
public:
  enum class Column { Group = 0, Role, Path, Size, Count };

  explicit DupGroupsModel(QObject *parent = nullptr);

  void setResult(const DeduplicationResult &result);

  int rowCount(const QModelIndex &parent = {}) const override;
  int columnCount(const QModelIndex &parent = {}) const override;
  QVariant data(const QModelIndex &index,
                int role = Qt::DisplayRole) const override;
  QVariant headerData(int section, Qt::Orientation orientation,
                      int role = Qt::DisplayRole) const override;
  const DuplicateRow &rowAt(int row) const;

private:
  std::vector<DuplicateRow> rows_;
};

} // namespace duphunter