#include "learning_breakdown.hpp"

#include "kernel_worker.hpp"
#include "workspace.hpp"

#include <QJsonArray>
#include <QJsonObject>

LearningBreakdown::LearningBreakdown(KernelWorker *worker, Workspace *workspace, QObject *parent)
    : QObject(parent), worker_(worker), workspace_(workspace) {
    connect(worker_, &KernelWorker::finished, this,
            [this](quint64 id, bool ok, const QJsonDocument &document, const QString &error) {
                if (id != job_)
                    return;
                job_ = 0;
                busy_ = false;
                emit busyChanged();
                if (!workspace_ || !workspace_->isOpen() || workspace_->path() != workspacePath_) {
                    error_ = tr("The workspace changed before performance breakdown loaded.");
                } else if (!ok) {
                    error_ = error;
                } else {
                    rows_.clear();
                    for (const auto &value : document.array()) {
                        const auto object = value.toObject();
                        rows_.append({object.value(QStringLiteral("label")).toString(),
                                      object.value(QStringLiteral("total")).toInt(),
                                      object.value(QStringLiteral("graded")).toInt(),
                                      object.value(QStringLiteral("correct")).toInt()});
                    }
                    error_.clear();
                    if (!loaded_) {
                        loaded_ = true;
                        emit loadedChanged();
                    }
                }
                emit changed();
            });
    connect(workspace_, &Workspace::closed, this, &LearningBreakdown::reset);
}

QVariantList LearningBreakdown::rows() const {
    QVariantList result;
    result.reserve(rows_.size());
    for (const auto &row : rows_) {
        result.append(QVariantMap{{QStringLiteral("label"), row.label},
                                  {QStringLiteral("total"), row.total},
                                  {QStringLiteral("graded"), row.graded},
                                  {QStringLiteral("correct"), row.correct},
                                  {QStringLiteral("accuracy"), row.graded > 0
                                                                      ? static_cast<double>(row.correct)
                                                                                / row.graded
                                                                      : 0.0}});
    }
    return result;
}

void LearningBreakdown::load(const QString &dimension) {
    if (job_) {
        worker_->cancel(job_);
        job_ = 0;
        if (busy_) {
            busy_ = false;
            emit busyChanged();
        }
    }
    if (dimension != QStringLiteral("exam") && dimension != QStringLiteral("section")
        && dimension != QStringLiteral("topic") && dimension != QStringLiteral("type")) {
        setError(tr("Choose an available Kernel performance dimension."));
        return;
    }
    if (dimension_ != dimension) {
        rows_.clear();
        if (loaded_) {
            loaded_ = false;
            emit loadedChanged();
        }
    }
    dimension_ = dimension;
    if (!workspace_ || !workspace_->isOpen() || workspace_->busy()) {
        setError(tr("Open a workspace before loading performance breakdowns."));
        return;
    }
    workspacePath_ = workspace_->path();
    job_ = worker_->submitCall(
            QStringLiteral("learning.breakdown"), workspacePath_,
            QJsonDocument(QJsonObject{{QStringLiteral("by"), dimension}}));
    if (job_ == 0) {
        setError(tr("The performance breakdown request could not be queued."));
        return;
    }
    error_.clear();
    busy_ = true;
    emit busyChanged();
    emit changed();
}

void LearningBreakdown::clearError() {
    if (error_.isEmpty())
        return;
    error_.clear();
    emit changed();
}

void LearningBreakdown::reset() {
    if (job_) {
        worker_->cancel(job_);
        job_ = 0;
    }
    rows_.clear();
    dimension_.clear();
    error_.clear();
    workspacePath_.clear();
    if (loaded_) {
        loaded_ = false;
        emit loadedChanged();
    }
    if (busy_) {
        busy_ = false;
        emit busyChanged();
    }
    emit changed();
}

void LearningBreakdown::setError(const QString &error) {
    error_ = error;
    emit changed();
}