#include "main_window.h"

#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QVBoxLayout>

namespace duphunter {

MainWindow::MainWindow(QWidget* parent) : QWidget(parent) {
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

    auto* main_layout = new QVBoxLayout(this);

    // Path row
    auto* path_layout = new QHBoxLayout();
    path_layout->addWidget(new QLabel("Path:"));
    path_edit_ = new QLineEdit();
    path_edit_->setPlaceholderText("D:/path/to/scan");
    path_layout->addWidget(path_edit_);
    browse_btn_ = new QPushButton("Browse...");
    path_layout->addWidget(browse_btn_);
    main_layout->addLayout(path_layout);

    // Cache row
    auto* cache_layout = new QHBoxLayout();
    cache_layout->addWidget(new QLabel("Cache (optional):"));
    cache_edit_ = new QLineEdit();
    cache_edit_->setPlaceholderText("dh_cache.db (leave empty to disable)");
    cache_layout->addWidget(cache_edit_);
    main_layout->addLayout(cache_layout);

    // Buttons row
    auto* button_layout = new QHBoxLayout();
    start_btn_ = new QPushButton("Start Scan");
    cancel_btn_ = new QPushButton("Cancel");
    button_layout->addWidget(start_btn_);
    button_layout->addWidget(cancel_btn_);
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
    connect(browse_btn_, &QPushButton::clicked, this, &MainWindow::onBrowseClicked);
    connect(start_btn_, &QPushButton::clicked, this, &MainWindow::onStartClicked);
    connect(cancel_btn_, &QPushButton::clicked, this, &MainWindow::onCancelClicked);

    connect(worker_, &ScanWorker::scanStarted, this, &MainWindow::onScanStarted);
    connect(worker_, &ScanWorker::statusChanged, this, &MainWindow::onStatusChanged);
    connect(worker_, &ScanWorker::scanFinished, this, &MainWindow::onScanFinished);
    connect(worker_, &ScanWorker::errorOccurred, this, &MainWindow::onError);
    connect(path_edit_, &QLineEdit::textChanged, this, [this](const QString& text) {
    if (!cancel_btn_->isEnabled()) {
        start_btn_->setEnabled(!text.trimmed().isEmpty());
    }
});
}

void MainWindow::setScanningState(bool scanning) {
    path_edit_->setEnabled(!scanning);
    cache_edit_->setEnabled(!scanning);
    browse_btn_->setEnabled(!scanning);
    start_btn_->setEnabled(!scanning);
    cancel_btn_->setEnabled(scanning);
    progress_bar_->setVisible(scanning);
}

void MainWindow::onBrowseClicked() {
    const QString dir = QFileDialog::getExistingDirectory(this, "Select Directory");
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

void MainWindow::onScanStarted() {
    status_label_->setText("Starting scan...");
}

void MainWindow::onStatusChanged(const QString& message) {
    status_label_->setText(message);
}

void MainWindow::onScanFinished(const DeduplicationResult& result) {
    model_->setResult(result);
    setScanningState(false);

    table_view_->setColumnWidth(static_cast<int>(DupGroupsModel::Column::Path), 500);
}

void MainWindow::onError(const QString& error) {
    QMessageBox::critical(this, "Error", error);
    setScanningState(false);
}

} // namespace duphunter