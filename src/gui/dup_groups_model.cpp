#include "dup_groups_model.h"
#include "duphunter/cli.h"
#include <QBrush>
#include <QColor>
#include <QString>
#include <QVariant>

namespace duphunter {

QString toQString(const std::filesystem::path &path) {
#ifdef _WIN32
  return QString::fromStdWString(path.wstring());
#else
  return QString::fromStdString(path.string());
#endif
}

DupGroupsModel::DupGroupsModel(QObject *parent) : QAbstractTableModel(parent) {}

int DupGroupsModel::rowCount(const QModelIndex &parent) const {
  if (parent.isValid())
    return 0;
  return static_cast<int>(rows_.size());
}

int DupGroupsModel::columnCount(const QModelIndex &parent) const {
  if (parent.isValid())
    return 0;
  return static_cast<int>(Column::Count);
}

QVariant DupGroupsModel::data(const QModelIndex &index, int role) const {
  if (!index.isValid() || index.row() < 0 ||
      index.row() >= static_cast<int>(rows_.size()) || index.column() < 0 ||
      index.column() >= static_cast<int>(Column::Count)) {
    return {};
  }

  const auto &row = rows_[static_cast<std::size_t>(index.row())];
  const auto col = static_cast<Column>(index.column());

  if (role == Qt::DisplayRole) {
    switch (col) {
    case Column::Group:
      return row.group;
    case Column::Role:
      return row.is_keep ? QStringLiteral("KEEP") : QStringLiteral("DUP");
    case Column::Path:
      return toQString(row.path);
    case Column::Size:
      return QString::fromStdString(format_size(row.size_bytes));
    case Column::Count:
      return {};
    }
  }

  if (role == Qt::ForegroundRole) {
    if (col == Column::Role) {
      return row.is_keep ? QColor(Qt::green) : QColor(Qt::red);
    }
    return {};
  }

  if (role == Qt::TextAlignmentRole) {
    if (col == Column::Group)
      return int(Qt::AlignCenter);
    if (col == Column::Size)
      return int(Qt::AlignRight | Qt::AlignVCenter);
    return {};
  }

  return {};
}

QVariant DupGroupsModel::headerData(int section, Qt::Orientation orientation,
                                    int role) const {
  if (role != Qt::DisplayRole || orientation != Qt::Horizontal) {
    return {};
  }

  switch (static_cast<Column>(section)) {
  case Column::Group:
    return QStringLiteral("Group");
  case Column::Role:
    return QStringLiteral("Role");
  case Column::Path:
    return QStringLiteral("Path");
  case Column::Size:
    return QStringLiteral("Size");
  case Column::Count:
  default:
    return {};
  }
}

void DupGroupsModel::setResult(const DeduplicationResult &result) {
  beginResetModel();
  rows_.clear();
  rows_.reserve(result.groups.size() * 3);

  int group_num = 1;
  for (const auto &group : result.groups) {
    for (size_t i = 0; i < group.files.size(); ++i) {
      const auto &file = group.files[i];
      rows_.push_back(
          DuplicateRow{group_num, i == 0, file.path, file.size_bytes});
    }
    ++group_num;
  }

  endResetModel();
}

const DuplicateRow& DupGroupsModel::rowAt(int row) const {
  return rows_.at(static_cast<std::size_t>(row));
}
} // namespace duphunter