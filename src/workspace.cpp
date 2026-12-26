#include "workspace.hpp"

#include "kernel_client.hpp"
#include "kernel_worker.hpp"

#include <QDir>
#include <QFileInfo>
#include <QJsonObject>
#include <QJsonValue>

Workspace::Workspace(KernelWorker *worker, QObject *parent) : QObject(parent), worker_(worker) {
    connect(worker_, &KernelWorker::finished, this,
            [this](quint64 id, bool ok, const QJsonDocument &document, const QString &error) {
                if (id == compatibilityJob_) {
                    compatibilityJob_ = 0;
                    const auto object = document.object();
                    abiVersion_ = object.value(QStringLiteral("abiVersion")).toInt();
                    kernelVersion_ = object.value(QStringLiteral("kernelVersion")).toString();
                    compatible_ = object.value(QStringLiteral("compatible")).toBool();
                    emit changed();
                    return;
                }
                if (id == lifecycleJob_) {
                    lifecycleJob_ = 0;
                    busy_ = false;
                    if (!ok) {
                        if (!closing_)
                            setError(error);
                        else
                            emit changed();
                        closing_ = false;
                        return;
                    }
                    if (closing_) {
                        closing_ = false;
                        error_.clear();
                        emit changed();
                        return;
                    }
                    path_ = pendingPath_;
                    directory_ = QUrl::fromLocalFile(path_);
                    pendingPath_.clear();
                    open_ = true;
                    error_.clear();
                    setSummary(document);
                    emit opened();
                    emit changed();
                    return;
                }
                if (id != summaryJob_)
                    return;
                summaryJob_ = 0;
                if (!ok) {
                    setError(error);
                    return;
                }
                error_.clear();
                setSummary(document);
                emit changed();
            });
    compatibilityJob_ = worker_->submit(KernelWorker::Task::Compatibility, {});
}

bool Workspace::openWorkspace(const QUrl &directory) {
    if (!directory.isLocalFile() || directory.toLocalFile().isEmpty()) {
        setError(tr("Choose a local workspace folder."));
        return false;
    }
    const auto local = directory.toLocalFile();
    if (!QDir().mkpath(local)) {
        setError(tr("Could not create the workspace folder."));
        return false;
    }
    const auto path = QDir::cleanPath(QDir(local).absolutePath());
    pendingUpgradeDirectory_ = QUrl();
    upgradeWarningRequired_ = false;
    if (QFileInfo::exists(hasu::databasePath(path))) {
        pendingUpgradeDirectory_ = QUrl::fromLocalFile(path);
        upgradeWarningRequired_ = true;
        error_.clear();
        emit changed();
        return true;
    }
    return beginOpenWorkspace(QUrl::fromLocalFile(path));
}

void Workspace::confirmWorkspaceUpgrade() {
    if (!upgradeWarningRequired_ || pendingUpgradeDirectory_.isEmpty())
        return;
    const auto directory = pendingUpgradeDirectory_;
    pendingUpgradeDirectory_ = QUrl();
    upgradeWarningRequired_ = false;
    beginOpenWorkspace(directory);
}

void Workspace::cancelWorkspaceUpgrade() {
    if (!upgradeWarningRequired_)
        return;
    pendingUpgradeDirectory_ = QUrl();
    upgradeWarningRequired_ = false;
    emit changed();
}

bool Workspace::beginOpenWorkspace(const QUrl &directory) {
    if (!directory.isLocalFile() || directory.toLocalFile().isEmpty())
        return false;
    const auto path = QDir::cleanPath(QDir(directory.toLocalFile()).absolutePath());
    const auto wasOpen = open_;
    open_ = false;
    busy_ = true;
    closing_ = false;
    path_.clear();
    directory_ = directory;
    pendingPath_ = path;
    questionCount_ = 0;
    lastResult_.clear();
    summaryJob_ = 0;
    error_.clear();
    if (wasOpen)
        emit closed();
    lifecycleJob_ = worker_->submit(KernelWorker::Task::OpenWorkspace, path);
    emit changed();
    return true;
}

void Workspace::refreshSummary() {
    if (!open_ || busy_ || path_.isEmpty())
        return;
    summaryJob_ = worker_->submit(KernelWorker::Task::Summary, path_);
}

void Workspace::closeWorkspace() {
    if (!open_ && !busy_ && pendingPath_.isEmpty() && directory_.isEmpty())
        return;
    const auto wasOpen = open_;
    pendingUpgradeDirectory_ = QUrl();
    upgradeWarningRequired_ = false;
    open_ = false;
    busy_ = true;
    closing_ = true;
    directory_ = QUrl();
    path_.clear();
    pendingPath_.clear();
    questionCount_ = 0;
    lastResult_.clear();
    summaryJob_ = 0;
    error_.clear();
    if (wasOpen)
        emit closed();
    lifecycleJob_ = worker_->submit(KernelWorker::Task::CloseWorkspace, {});
    emit changed();
}

void Workspace::clearError() {
    if (error_.isEmpty())
        return;
    error_.clear();
    emit changed();
}

void Workspace::setError(const QString &error) {
    error_ = error;
    emit changed();
}

void Workspace::setSummary(const QJsonDocument &document) {
    const auto object = document.object();
    questionCount_ = object.value(QStringLiteral("questionCount")).toInt();
    const auto last = object.value(QStringLiteral("lastResult"));
    lastResult_ = last.isObject() ? last.toObject().toVariantMap() : QVariantMap{};
}
