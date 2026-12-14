#include "history.hpp"

#include "kernel_worker.hpp"
#include "workspace.hpp"

#include <QDateTime>
#include <QJsonValue>
#include <QLocale>

HistoryModel::HistoryModel(KernelWorker *worker, const Workspace *workspace, QObject *parent)
    : QAbstractListModel(parent), worker_(worker), workspace_(workspace) {
    connect(worker_, &KernelWorker::finished, this, &HistoryModel::handleFinished);
    connect(workspace_, &Workspace::closed, this, &HistoryModel::reset);
}

int HistoryModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : rows_.size(); }

QVariant HistoryModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rows_.size())
        return {};
    const auto &entry = rows_.at(index.row());
    switch (role) {
    case SessionRole:
        return QVariant::fromValue<qlonglong>(entry.session);
    case WhenRole:
        return QLocale().toString(QDateTime::fromMSecsSinceEpoch(entry.whenMs), QLocale::ShortFormat);
    case WhenMsRole:
        return QVariant::fromValue<qlonglong>(entry.whenMs);
    case PointsRole:
        return entry.points;
    case MaxPointsRole:
        return entry.maxPoints;
    case CorrectRole:
        return entry.correct;
    case TotalRole:
        return entry.total;
    case PendingRole:
        return entry.pending;
    case SummaryRole:
        return QStringLiteral("%1 / %2 points · %3 of %4 correct")
            .arg(entry.points, 0, 'g', 4)
            .arg(entry.maxPoints, 0, 'g', 4)
            .arg(entry.correct)
            .arg(entry.total);
    case DataRole:
        return QVariantMap{{QStringLiteral("session"), QVariant::fromValue<qlonglong>(entry.session)},
                           {QStringLiteral("result"), entry.result.toVariantMap()},
                           {QStringLiteral("responses"), entry.responses.toVariantList()},
                           {QStringLiteral("rows"), entry.rows.toVariantList()},
                           {QStringLiteral("whenMs"), QVariant::fromValue<qlonglong>(entry.whenMs)}};
    default:
        return {};
    }
}

QHash<int, QByteArray> HistoryModel::roleNames() const {
    return {{SessionRole, "session"}, {WhenRole, "when"},       {WhenMsRole, "whenMs"},
            {PointsRole, "points"},   {MaxPointsRole, "maxPoints"}, {CorrectRole, "correct"},
            {TotalRole, "total"},     {PendingRole, "pending"}, {SummaryRole, "summary"},
            {DataRole, "data"}};
}

void HistoryModel::load() {
    if (job_) {
        worker_->cancel(job_);
        job_ = 0;
    }
    if (!workspace_ || workspace_->path().isEmpty()) {
        setHistory({});
        if (!loaded_) {
            loaded_ = true;
            emit loadedChanged();
        }
        updateBusy();
        return;
    }
    error_.clear();
    job_ = worker_->submit(KernelWorker::Task::History, workspace_->path());
    updateBusy();
}

void HistoryModel::reset() {
    if (job_) {
        worker_->cancel(job_);
        job_ = 0;
    }
    cancelReviews();
    loaded_ = false;
    error_.clear();
    setHistory({});
    updateBusy();
    emit loadedChanged();
}

void HistoryModel::setHistory(const QJsonArray &history) {
    beginResetModel();
    rows_.clear();
    rows_.reserve(history.size());
    for (int position = history.size() - 1; position >= 0; --position) {
        const auto object = history.at(position).toObject();
        const auto result = object.value(QStringLiteral("result")).toObject();
        Entry entry;
        entry.session = object.value(QStringLiteral("session")).toInteger();
        entry.result = result;
        entry.responses = object.value(QStringLiteral("responses")).toArray();
        entry.rows = object.value(QStringLiteral("rows")).toArray();
        entry.whenMs = result.value(QStringLiteral("completedAt")).toInteger();
        entry.points = result.value(QStringLiteral("points")).toDouble();
        entry.maxPoints = result.value(QStringLiteral("maxPoints")).toDouble();
        entry.correct = result.value(QStringLiteral("correct")).toInt();
        entry.total = result.value(QStringLiteral("total")).toInt();
        entry.pending = result.value(QStringLiteral("pending")).toInt();
        rows_.append(entry);
    }
    endResetModel();
    emit changed();
}

QVariantMap HistoryModel::at(int index) const {
    if (index < 0 || index >= rows_.size())
        return {};
    const auto &entry = rows_.at(index);
    return {{QStringLiteral("session"), QVariant::fromValue<qlonglong>(entry.session)},
            {QStringLiteral("when"), QLocale().toString(QDateTime::fromMSecsSinceEpoch(entry.whenMs), QLocale::ShortFormat)},
            {QStringLiteral("result"), entry.result.toVariantMap()},
            {QStringLiteral("responses"), entry.responses.toVariantList()},
            {QStringLiteral("rows"), entry.rows.toVariantList()}};
}

quint64 HistoryModel::rate(qint64 row, const QString &rating) {
    if (!workspace_ || !workspace_->isOpen()) {
        error_ = tr("Open a workspace first.");
        emit changed();
        return 0;
    }
    QJsonObject request{{QStringLiteral("row"), row},
                        {QStringLiteral("rating"), rating},
                        {QStringLiteral("now"), QDateTime::currentMSecsSinceEpoch()}};
    const auto path = workspace_->path();
    const auto job = worker_->submit(KernelWorker::Task::RecordReview, path,
                                     QJsonDocument(request));
    reviewJobs_.insert(job, {path});
    error_.clear();
    updateBusy();
    emit changed();
    return job;
}

void HistoryModel::handleFinished(quint64 id, bool ok, const QJsonDocument &document,
                                  const QString &error) {
    if (id == job_) {
        job_ = 0;
        if (!ok) {
            error_ = error;
            emit changed();
            updateBusy();
            return;
        }
        error_.clear();
        setHistory(document.array());
        if (!loaded_) {
            loaded_ = true;
            emit loadedChanged();
        }
        updateBusy();
        return;
    }

    auto found = reviewJobs_.find(id);
    if (found == reviewJobs_.end())
        return;
    const auto request = found.value();
    reviewJobs_.erase(found);
    const bool currentWorkspace = workspace_ && workspace_->isOpen()
                                  && workspace_->path() == request.workspacePath;
    if (!currentWorkspace) {
        emit reviewCompleted(id, {{QStringLiteral("ok"), false},
                                  {QStringLiteral("cancelled"), true},
                                  {QStringLiteral("error"),
                                   tr("The workspace changed before this review was recorded.")}});
        updateBusy();
        return;
    }
    if (!ok) {
        error_ = error;
        emit changed();
        emit reviewCompleted(id, {{QStringLiteral("ok"), false},
                                  {QStringLiteral("error"), error}});
        updateBusy();
        return;
    }

    error_.clear();
    const auto next = document.object();
    const auto due = next.value(QStringLiteral("due")).toInteger();
    const QVariantMap result{{QStringLiteral("ok"), true},
                             {QStringLiteral("due"), due},
                             {QStringLiteral("dueText"), QLocale().toString(
                                  QDateTime::fromMSecsSinceEpoch(due), QLocale::ShortFormat)},
                             {QStringLiteral("interval"),
                              next.value(QStringLiteral("interval")).toInt()}};
    emit reviewCompleted(id, result);
    load();
    updateBusy();
}

void HistoryModel::updateBusy() {
    const bool busy = job_ != 0 || !reviewJobs_.isEmpty();
    if (busy_ == busy)
        return;
    busy_ = busy;
    emit busyChanged();
}

void HistoryModel::cancelReviews() {
    const auto ids = reviewJobs_.keys();
    for (const auto id : ids) {
        reviewJobs_.remove(id);
        worker_->cancel(id);
        emit reviewCompleted(id, {{QStringLiteral("ok"), false},
                                  {QStringLiteral("cancelled"), true},
                                  {QStringLiteral("error"),
                                   tr("The workspace changed before this review was recorded.")}});
    }
}
