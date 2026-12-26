#include "transfer.hpp"

#include "kernel_worker.hpp"
#include "workspace.hpp"

#include <algorithm>
#include <QFileInfo>
#include <QJsonObject>
#include <QJsonValue>

Transfer::Transfer(KernelWorker *worker, const Workspace *workspace, QObject *parent)
    : QObject(parent), worker_(worker), workspace_(workspace) {
    connect(worker_, &KernelWorker::progress, this,
            [this](quint64 id, qint64 completed, qint64 total) {
                if (id != job_)
                    return;
                progress_ = total > 0
                                ? std::clamp(static_cast<double>(completed)
                                                     / static_cast<double>(total),
                                             0.0, 1.0)
                                : 0.0;
                emit progressChanged();
            });
    connect(worker_, &KernelWorker::finished, this,
            [this](quint64 id, bool ok, const QJsonDocument &document, const QString &error) {
                if (id != job_)
                    return;
                job_ = 0;
                setBusy(false);
                if (!ok) {
                    finishWithError(error);
                    return;
                }
                const auto object = document.object();
                if (exporting_) {
                    lastExported_ = object.value(QStringLiteral("count")).toInt();
                    status_ = tr("Exported %1 question(s) to %2").arg(lastExported_).arg(fileName_);
                    emit statusChanged();
                    emit exported(lastExported_, exportPath_);
                } else {
                    lastAdded_ = object.value(QStringLiteral("added")).toInt();
                    status_ = tr("Added %1 question(s) from %2").arg(lastAdded_).arg(fileName_);
                    emit statusChanged();
                    emit imported(lastAdded_);
                }
                error_.clear();
                progress_ = 1.0;
                emit errorChanged();
                emit progressChanged();
            });
    connect(workspace_, &Workspace::closed, this, [this] {
        if (job_) {
            worker_->cancel(job_);
            job_ = 0;
        }
        setBusy(false);
        status_.clear();
        error_.clear();
        progress_ = 0;
        emit statusChanged();
        emit errorChanged();
        emit progressChanged();
    });
}

void Transfer::importPath(const QString &path) {
    importUrl(QUrl::fromLocalFile(path.trimmed()));
}

void Transfer::importUrl(const QUrl &url) {
    if (busy_)
        return;
    if (!url.isLocalFile()) {
        finishWithError(tr("Choose a local question file."));
        return;
    }
    if (!workspace_->isOpen()) {
        finishWithError(tr("Open a workspace before importing questions."));
        return;
    }
    const QFileInfo info(url.toLocalFile());
    if (!info.exists() || !info.isFile()) {
        finishWithError(tr("That file no longer exists."));
        return;
    }
    if (info.size() > KernelWorker::ImportLimit) {
        finishWithError(tr("Choose a question file up to 32 MiB."));
        return;
    }
    exporting_ = false;
    fileName_ = info.fileName();
    error_.clear();
    status_ = tr("Importing %1…").arg(fileName_);
    progress_ = 0;
    emit errorChanged();
    emit statusChanged();
    emit progressChanged();
    job_ = worker_->submit(KernelWorker::Task::Import, workspace_->path(), {},
                           url.toLocalFile(), KernelWorker::ImportLimit);
    if (!job_) {
        finishWithError(tr("Could not start the import."));
        return;
    }
    setBusy(true);
}

void Transfer::exportUrl(const QUrl &url) {
    if (busy_)
        return;
    if (!url.isLocalFile()) {
        finishWithError(tr("Choose a local export file."));
        return;
    }
    if (!workspace_->isOpen()) {
        finishWithError(tr("Open a workspace before exporting questions."));
        return;
    }
    exporting_ = true;
    exportPath_ = url.toLocalFile();
    fileName_ = QFileInfo(exportPath_).fileName();
    error_.clear();
    status_ = tr("Exporting to %1…").arg(fileName_);
    progress_ = 0;
    emit errorChanged();
    emit statusChanged();
    emit progressChanged();
    job_ = worker_->submit(KernelWorker::Task::Export, workspace_->path(), {},
                           exportPath_);
    if (!job_) {
        finishWithError(tr("Could not start the export."));
        return;
    }
    setBusy(true);
}

void Transfer::cancel() {
    if (!job_)
        return;
    worker_->cancel(job_);
    status_ = tr("Cancelling…");
    emit statusChanged();
}

void Transfer::clearError() {
    if (error_.isEmpty())
        return;
    error_.clear();
    emit errorChanged();
}

void Transfer::finishWithError(const QString &message) {
    error_ = message;
    status_.clear();
    progress_ = 0;
    setBusy(false);
    emit errorChanged();
    emit statusChanged();
    emit progressChanged();
}

void Transfer::setBusy(bool busy) {
    if (busy_ == busy)
        return;
    busy_ = busy;
    emit busyChanged();
}
