#pragma once

#include <QObject>
#include <QUrl>

class KernelWorker;
class Workspace;

// Import and export run on KernelWorker with progress and cancellation. The
// original file bytes are handed to Kernel untouched; Desktop only reads and
// writes the surrounding file.
class Transfer : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool cancellable READ cancellable NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged)
    Q_PROPERTY(QString fileName READ fileName NOTIFY statusChanged)
    Q_PROPERTY(int lastAdded READ lastAdded NOTIFY statusChanged)
    Q_PROPERTY(int lastExported READ lastExported NOTIFY statusChanged)
public:
    Transfer(KernelWorker *worker, const Workspace *workspace, QObject *parent = nullptr);

    bool busy() const { return busy_; }
    bool cancellable() const { return busy_ && job_ != 0; }
    QString error() const { return error_; }
    QString status() const { return status_; }
    double progress() const { return progress_; }
    QString fileName() const { return fileName_; }
    int lastAdded() const { return lastAdded_; }
    int lastExported() const { return lastExported_; }

    Q_INVOKABLE void importPath(const QString &path);
    Q_INVOKABLE void importUrl(const QUrl &url);
    Q_INVOKABLE void exportUrl(const QUrl &url);
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void clearError();

signals:
    void busyChanged();
    void errorChanged();
    void statusChanged();
    void progressChanged();
    void imported(int added);
    void exported(int count, const QString &path);

private:
    void finishWithError(const QString &message);
    void setBusy(bool busy);

    KernelWorker *worker_;
    const Workspace *workspace_;
    QString error_;
    QString status_;
    QString fileName_;
    QString exportPath_;
    double progress_ = 0;
    int lastAdded_ = 0;
    int lastExported_ = 0;
    bool busy_ = false;
    quint64 job_ = 0;
    bool exporting_ = false;
};
