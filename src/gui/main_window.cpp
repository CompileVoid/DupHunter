#include "main_window.h"
#include "duphunter/cli.h"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QVBoxLayout>

namespace duphunter {

MainWindow::MainWindow(QWidget *parent) : QWidget(parent) {
  setupUI();

  worker_thread_ = new QThread(this);
  worker_ = new ScanWorker();
  worker_->moveToThread(worker_thread_);

  model_ = new DupGroupsModel(this);
  table_view_->setModel(model_);

  setupConnections();

  worker_thread_->start();

  setScanningState(false);
}

MainWindow::~MainWindow() {
  worker_->requestCancel();
  worker_thread_->quit();
  worker_thread_->wait();
  delete worker_;
}

void MainWindow::setupUI() {
  setWindowTitle("DupHunter");
  resize(900, 600);

  auto *main_layout = new QVBoxLayout(this);

  // Path row
  auto *path_layout = new QHBoxLayout();
  path_layout->addWidget(new QLabel("Path:"));
  path_edit_ = new QLineEdit();
  path_edit_->setPlaceholderText("D:/path/to/scan");
  path_layout->addWidget(path_edit_);
  browse_btn_ = new QPushButton("Browse...");
  path_layout->addWidget(browse_btn_);
  main_layout->addLayout(path_layout);

  // Cache row
  auto *cache_layout = new QHBoxLayout();
  cache_layout->addWidget(new QLabel("Cache (optional):"));
  cache_edit_ = new QLineEdit();
  cache_edit_->setPlaceholderText("dh_cache.db (leave empty to disable)");
  cache_layout->addWidget(cache_edit_);
  main_layout->addLayout(cache_layout);

  // Buttons row
  auto *button_layout = new QHBoxLayout();
  start_btn_ = new QPushButton("Start Scan");
  cancel_btn_ = new QPushButton("Cancel");
  delete_btn_ = new QPushButton("Delete selected DUPs");
  delete_btn_->setEnabled(false);
  button_layout->addWidget(start_btn_);
  button_layout->addWidget(cancel_btn_);
  button_layout->addWidget(delete_btn_);
  button_layout->addStretch();
  main_layout->addLayout(button_layout);

  progress_bar_ = new QProgressBar();
  progress_bar_->setRange(0, 0);
  main_layout->addWidget(progress_bar_);

  status_label_ = new QLabel("Ready");
  main_layout->addWidget(status_label_);

  // Table
  table_view_ = new QTableView();
  table_view_->setAlternatingRowColors(true);
  table_view_->setSelectionBehavior(QAbstractItemView::SelectRows);
  table_view_->setSelectionMode(QAbstractItemView::SingleSelection);
  table_view_->horizontalHeader()->setStretchLastSection(true);
  table_view_->verticalHeader()->setVisible(false);
  main_layout->addWidget(table_view_);
}

void MainWindow::setupConnections() {
  connect(browse_btn_, &QPushButton::clicked, this,
          &MainWindow::onBrowseClicked);
  connect(start_btn_, &QPushButton::clicked, this, &MainWindow::onStartClicked);
  connect(cancel_btn_, &QPushButton::clicked, this,
          &MainWindow::onCancelClicked);
  connect(delete_btn_, &QPushButton::clicked, this,
          &MainWindow::onDeleteClicked);

  connect(worker_, &ScanWorker::scanStarted, this, &MainWindow::onScanStarted);
  connect(worker_, &ScanWorker::statusChanged, this,
          &MainWindow::onStatusChanged);
  connect(worker_, &ScanWorker::scanFinished, this,
          &MainWindow::onScanFinished);
  connect(worker_, &ScanWorker::errorOccurred, this, &MainWindow::onError);
  connect(worker_, &ScanWorker::deletionFinished, this,
          &MainWindow::onDeletionFinished);

  connect(table_view_->selectionModel(), &QItemSelectionModel::selectionChanged,
          this, [this](const QItemSelection &, const QItemSelection &) {
            updateDeleteButton();
          });

  connect(path_edit_, &QLineEdit::textChanged, this,
          [this](const QString &text) {
            if (!scanning_ && !deleting_) {
              start_btn_->setEnabled(!text.trimmed().isEmpty());
            }
          });
}

void MainWindow::setScanningState(bool scanning) {
  scanning_ = scanning;
  path_edit_->setEnabled(!scanning);
  cache_edit_->setEnabled(!scanning);
  browse_btn_->setEnabled(!scanning);
  start_btn_->setEnabled(!scanning && !path_edit_->text().trimmed().isEmpty());
  cancel_btn_->setEnabled(scanning);
  progress_bar_->setVisible(scanning);
  updateDeleteButton();
}

void MainWindow::onBrowseClicked() {
  const QString dir =
      QFileDialog::getExistingDirectory(this, "Select Directory");
  if (!dir.isEmpty()) {
    path_edit_->setText(dir);
  }
}

void MainWindow::onStartClicked() {
  const QString path = path_edit_->text().trimmed();
  if (path.isEmpty()) {
    QMessageBox::warning(this, "Error", "Please enter a path to scan");
    return;
  }

  const QString cache_path = cache_edit_->text().trimmed();
  setScanningState(true);

  QMetaObject::invokeMethod(worker_, [this, path, cache_path] {
    worker_->startScan(path, cache_path);
  });
}

void MainWindow::onCancelClicked() {
  worker_->requestCancel();
  cancel_btn_->setEnabled(false);
  status_label_->setText("Cancelling...");
}

void MainWindow::onScanStarted() { status_label_->setText("Starting scan..."); }

void MainWindow::onStatusChanged(const QString &message) {
  status_label_->setText(message);
}

void MainWindow::onScanFinished(const DeduplicationResult &result) {
  model_->setResult(result);
  setScanningState(false);

  table_view_->setColumnWidth(static_cast<int>(DupGroupsModel::Column::Path),
                              500);
}

void MainWindow::onError(const QString &error) {
  QMessageBox::critical(this, "Error", error);
  setScanningState(false);
}

void MainWindow::updateDeleteButton() {
  if (scanning_ || deleting_) {
    delete_btn_->setEnabled(false);
    return;
  }
  bool has_dup = false;
  for (const QModelIndex &idx : table_view_->selectionModel()->selectedRows()) {
    if (!model_->rowAt(idx.row()).is_keep) {
      has_dup = true;
      break;
    }
  }
  delete_btn_->setEnabled(has_dup);
}

void MainWindow::onDeleteClicked() {
  QStringList paths;
  std::uintmax_t total = 0;
  for (const QModelIndex &idx : table_view_->selectionModel()->selectedRows()) {
    const DuplicateRow &row = model_->rowAt(idx.row());
    if (row.is_keep)
      continue;
    paths << toQString(row.path);
    total += row.size_bytes;
  }
  if (paths.isEmpty())
    return;

  const auto answer = QMessageBox::question(
      this, "Confirm deletion",
      QString("Delete %1 duplicate file(s) (%2)?\nOriginals (KEEP) are not "
              "touched.")
          .arg(paths.size())
          .arg(QString::fromStdString(format_size(total))),
      QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
  if (answer != QMessageBox::Yes)
    return;

  deleting_ = true;
  start_btn_->setEnabled(false);
  updateDeleteButton();
  status_label_->setText("Deleting...");
  QMetaObject::invokeMethod(worker_,
                            [w = worker_, paths] { w->deleteFiles(paths); });
}

void MainWindow::onDeletionFinished(int deleted, int failed) {
  deleting_ = false;
  status_label_->setText(
      QString("Deleted %1, failed %2").arg(deleted).arg(failed));
  onStartClicked();
}

} // namespace duphunter