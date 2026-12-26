#pragma once

#include <QJsonDocument>
#include <QObject>
#include <QUrl>
#include <QVariantMap>

class KernelWorker;

// Projects the worker-owned Kernel workspace state into Qt properties. All
// lifecycle requests and operations are serialized by KernelWorker.
class Workspace : public QObject {
    Q_OBJECT
    Q_PROPERTY(QUrl directory READ directory NOTIFY changed)
    Q_PROPERTY(QString path READ path NOTIFY changed)
    Q_PROPERTY(bool open READ isOpen NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(int questionCount READ questionCount NOTIFY changed)
    Q_PROPERTY(QVariantMap lastResult READ lastResult NOTIFY changed)
    Q_PROPERTY(QString kernelVersion READ kernelVersion NOTIFY changed)
    Q_PROPERTY(int abiVersion READ abiVersion NOTIFY changed)
    Q_PROPERTY(bool compatible READ compatible NOTIFY changed)
    Q_PROPERTY(bool upgradeWarningRequired READ upgradeWarningRequired NOTIFY changed)
    Q_PROPERTY(QString pendingUpgradePath READ pendingUpgradePath NOTIFY changed)
public:
    explicit Workspace(KernelWorker *worker, QObject *parent = nullptr);

    QUrl directory() const { return directory_; }
    QString path() const { return path_; }
    bool isOpen() const { return open_; }
    bool busy() const { return busy_; }
    QString error() const { return error_; }
    int questionCount() const { return questionCount_; }
    QVariantMap lastResult() const { return lastResult_; }
    QString kernelVersion() const { return kernelVersion_; }
    int abiVersion() const { return abiVersion_; }
    bool compatible() const { return compatible_; }
    bool upgradeWarningRequired() const { return upgradeWarningRequired_; }
    QString pendingUpgradePath() const { return pendingUpgradeDirectory_.toLocalFile(); }

    Q_INVOKABLE bool openWorkspace(const QUrl &directory);
    Q_INVOKABLE void confirmWorkspaceUpgrade();
    Q_INVOKABLE void cancelWorkspaceUpgrade();
    Q_INVOKABLE void refreshSummary();
    Q_INVOKABLE void closeWorkspace();
    Q_INVOKABLE void clearError();

signals:
    void changed();
    void opened();
    void closed();

private:
    void setError(const QString &error);
    void setSummary(const QJsonDocument &document);
    bool beginOpenWorkspace(const QUrl &directory);

    KernelWorker *worker_;
    QUrl directory_;
    QUrl pendingUpgradeDirectory_;
    QString path_;
    QString pendingPath_;
    QString error_;
    QString kernelVersion_;
    quint64 compatibilityJob_ = 0;
    quint64 lifecycleJob_ = 0;
    quint64 summaryJob_ = 0;
    int abiVersion_ = 0;
    int questionCount_ = 0;
    QVariantMap lastResult_;
    bool open_ = false;
    bool busy_ = false;
    bool closing_ = false;
    bool compatible_ = false;
    bool upgradeWarningRequired_ = false;
};
