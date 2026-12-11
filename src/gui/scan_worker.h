#pragma once

#include "duphunter/deduplication.h"

#include <QObject>
#include <QString>
#include <atomic>

namespace duphunter {

class ScanWorker : public QObject {
    Q_OBJECT

public:
    explicit ScanWorker(QObject* parent = nullptr);

public slots:
    void startScan(const QString& rootPath, const QString& cachePath = {});
    void requestCancel();

    signals:
        void scanStarted();
    void statusChanged(const QString& message);
    void scanFinished(const DeduplicationResult& result);
    void errorOccurred(const QString& error);

private:
    std::atomic<bool> cancel_requested_{false};
};

} // namespace duphunter