#pragma once

#include "dup_groups_model.h"
#include "scan_worker.h"

#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QTableView>
#include <QThread>
#include <QWidget>

namespace duphunter {

class MainWindow : public QWidget {
  Q_OBJECT

public:
  explicit MainWindow(QWidget *parent = nullptr);
  ~MainWindow() override;

private slots:
  void onBrowseClicked();
  void onStartClicked();
  void onCancelClicked();
  void onScanStarted();
  void onStatusChanged(const QString &message);
  void onScanFinished(const DeduplicationResult &result);
  void onError(const QString &error);
  void onDeleteClicked();
  void onDeletionFinished(int deleted, int failed);

private:
  void setupUI();
  void setupConnections();
  void setScanningState(bool scanning);
  void updateDeleteButton();

  bool scanning_ = false;
  bool deleting_ = false;

  QLineEdit *path_edit_ = nullptr;
  QLineEdit *cache_edit_ = nullptr;
  QPushButton *browse_btn_ = nullptr;
  QPushButton *start_btn_ = nullptr;
  QPushButton *cancel_btn_ = nullptr;
  QPushButton* delete_btn_ = nullptr;
  QProgressBar *progress_bar_ = nullptr;
  QLabel *status_label_ = nullptr;
  QTableView *table_view_ = nullptr;

  QThread *worker_thread_ = nullptr;
  ScanWorker *worker_ = nullptr;
  DupGroupsModel *model_ = nullptr;
};

} // namespace duphunter