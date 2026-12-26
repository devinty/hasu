#include "analytics.hpp"

#include "kernel_worker.hpp"
#include "workspace.hpp"

#include <QJsonArray>
#include <QJsonValue>

Analytics::Analytics(KernelWorker *worker, const Workspace *workspace, QObject *parent)
    : QObject(parent), worker_(worker), workspace_(workspace) {
    connect(worker_, &KernelWorker::finished, this,
            [this](quint64 id, bool ok, const QJsonDocument &document, const QString &error) {
                if (id != job_)
                    return;
                job_ = 0;
                busy_ = false;
                emit busyChanged();
                if (!ok) {
                    error_ = error;
                    emit changed();
                    return;
                }
                error_.clear();
                setData(document.object());
                loaded_ = true;
                emit loadedChanged();
            });
    connect(workspace_, &Workspace::closed, this, &Analytics::reset);
}

void Analytics::load() {
    if (job_) {
        worker_->cancel(job_);
        job_ = 0;
    }
    if (!workspace_ || workspace_->path().isEmpty()) {
        setData({});
        loaded_ = true;
        emit loadedChanged();
        return;
    }
    busy_ = true;
    emit busyChanged();
    job_ = worker_->submit(KernelWorker::Task::Analytics, workspace_->path());
}

void Analytics::reset() {
    if (job_) {
        worker_->cancel(job_);
        job_ = 0;
    }
    busy_ = false;
    loaded_ = false;
    error_.clear();
    setData({});
    emit busyChanged();
    emit loadedChanged();
}

void Analytics::setData(const QJsonObject &data) {
    data_ = data.toVariantMap();
    graded_ = data.value(QStringLiteral("graded")).toInt();
    const auto correct = data.value(QStringLiteral("correct")).toInt();
    attemptedRows_ = data.value(QStringLiteral("attemptedRows")).toInt();
    mastered_ = data.value(QStringLiteral("twoSuccessStreakRows")).toInt();
    accuracy_ = graded_ > 0 ? static_cast<double>(correct) / graded_ : 0.0;

    const auto retention = data.value(QStringLiteral("retention")).toObject();
    retentionGraded_ = retention.value(QStringLiteral("graded")).toInt();
    const auto retained = retention.value(QStringLiteral("correct")).toInt();
    retentionRate_ = retentionGraded_ > 0 ? static_cast<double>(retained) / retentionGraded_ : 0.0;

    QVariantList bins;
    const auto confidence = data.value(QStringLiteral("confidence")).toObject();
    const QStringList order{QStringLiteral("Guessing"), QStringLiteral("Unsure"), QStringLiteral("Certain")};
    QStringList names = order;
    for (auto it = confidence.begin(); it != confidence.end(); ++it) {
        if (!names.contains(it.key()))
            names.append(it.key());
    }
    for (const auto &name : names) {
        const auto bin = confidence.value(name).toObject();
        const auto binGraded = bin.value(QStringLiteral("graded")).toInt();
        if (binGraded <= 0 && !confidence.contains(name))
            continue;
        const auto binCorrect = bin.value(QStringLiteral("correct")).toInt();
        bins.append(QVariantMap{{QStringLiteral("name"), name},
                                {QStringLiteral("graded"), binGraded},
                                {QStringLiteral("correct"), binCorrect},
                                {QStringLiteral("accuracy"), binGraded > 0
                                     ? static_cast<double>(binCorrect) / binGraded
                                     : 0.0}});
    }
    confidence_ = bins;
    emit changed();
}
