#include "history.hpp"

#include "kernel_worker.hpp"
#include "presentation.hpp"
#include "workspace.hpp"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QLocale>

namespace {

QString jsonValueText(const QJsonValue &value) {
    if (value.isUndefined())
        return {};
    if (value.isArray())
        return QString::fromUtf8(QJsonDocument(value.toArray()).toJson(QJsonDocument::Compact));
    if (value.isObject())
        return QString::fromUtf8(QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact));
    QJsonArray wrapper;
    wrapper.append(value);
    const auto encoded = QJsonDocument(wrapper).toJson(QJsonDocument::Compact);
    return QString::fromUtf8(encoded.mid(1, encoded.size() - 2));
}

} // namespace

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
                           {QStringLiteral("sessionId"), QString::number(entry.session)},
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
        pageCursors_ = {0};
        pageCursorIndex_ = 0;
        nextCursor_ = 0;
        canNextPage_ = false;
        if (!loaded_) {
            loaded_ = true;
            emit loadedChanged();
        }
        updateBusy();
        return;
    }
    error_.clear();
    QJsonObject request{{QStringLiteral("limit"), 50}};
    if (pageCursorIndex_ > 0)
        request.insert(QStringLiteral("before"), QJsonValue(pageCursors_.at(pageCursorIndex_)));
    job_ = worker_->submitCall(QStringLiteral("attempt.page"), workspace_->path(),
                               QJsonDocument(request));
    updateBusy();
    emit changed();
}

void HistoryModel::nextPage() {
    if (busy_ || !canNextPage_)
        return;
    if (pageCursorIndex_ + 1 == pageCursors_.size())
        pageCursors_.append(nextCursor_);
    ++pageCursorIndex_;
    canNextPage_ = false;
    load();
}

void HistoryModel::previousPage() {
    if (busy_ || pageCursorIndex_ <= 0)
        return;
    --pageCursorIndex_;
    canNextPage_ = false;
    load();
}

void HistoryModel::reset() {
    if (job_) {
        worker_->cancel(job_);
        job_ = 0;
    }
    cancelReviews();
    pageCursors_ = {0};
    pageCursorIndex_ = 0;
    nextCursor_ = 0;
    canNextPage_ = false;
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
    for (const auto &value : history) {
        const auto object = value.toObject();
        const auto result = object.value(QStringLiteral("result")).toObject();
        Entry entry;
        entry.session = object.value(QStringLiteral("session")).toInteger();
        entry.result = result;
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
            {QStringLiteral("sessionId"), QString::number(entry.session)},
            {QStringLiteral("when"), QLocale().toString(QDateTime::fromMSecsSinceEpoch(entry.whenMs), QLocale::ShortFormat)},
            {QStringLiteral("result"), entry.result.toVariantMap()},
            {QStringLiteral("whenMs"), QVariant::fromValue<qlonglong>(entry.whenMs)}};
}

quint64 HistoryModel::loadReview(const QString &sessionId) {
    bool valid = false;
    const auto session = sessionId.toLongLong(&valid);
    if (!workspace_ || !workspace_->isOpen() || !valid || session <= 0) {
        error_ = tr("Choose a completed attempt in an open workspace.");
        emit changed();
        return 0;
    }
    const auto path = workspace_->path();
    const auto job = worker_->submitCall(
            QStringLiteral("exam.review"), path,
            QJsonDocument(QJsonObject{{QStringLiteral("session"), QJsonValue(session)}}));
    reviewPageJobs_.insert(job, {path});
    error_.clear();
    updateBusy();
    emit changed();
    return job;
}

quint64 HistoryModel::rate(const QString &rowId, const QString &rating) {
    if (!workspace_ || !workspace_->isOpen()) {
        error_ = tr("Open a workspace first.");
        emit changed();
        return 0;
    }
    bool valid = false;
    const auto row = rowId.toLongLong(&valid);
    if (!valid || row < 0) {
        error_ = tr("This question has an invalid workspace row identifier.");
        emit changed();
        return 0;
    }
    QJsonObject request{{QStringLiteral("row"), QJsonValue(row)},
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
        const auto page = document.object();
        setHistory(page.value(QStringLiteral("items")).toArray());
        const auto next = page.value(QStringLiteral("next"));
        canNextPage_ = !next.isNull() && !next.isUndefined();
        if (canNextPage_)
            nextCursor_ = next.toInteger();
        emit changed();
        if (!loaded_) {
            loaded_ = true;
            emit loadedChanged();
        }
        updateBusy();
        return;
    }

    auto pageReview = reviewPageJobs_.find(id);
    if (pageReview != reviewPageJobs_.end()) {
        const auto request = pageReview.value();
        reviewPageJobs_.erase(pageReview);
        if (!currentWorkspace(request.workspacePath)) {
            emit reviewLoaded(id, false, {},
                              tr("The workspace changed before historical review loaded."));
        } else if (!ok) {
            error_ = error;
            emit changed();
            emit reviewLoaded(id, false, {}, error);
        } else {
            error_.clear();
            auto review = document.object().toVariantMap();
            QVariantList rowIds;
            for (const auto &value : document.object().value(QStringLiteral("rows")).toArray())
                rowIds.append(QString::number(value.toInteger()));
            review.insert(QStringLiteral("rows"), rowIds);
            QVariantList displayItems;
            QVariantList answerKeys;
            for (const auto &value : document.object().value(QStringLiteral("questions")).toArray()) {
                const auto question = value.toObject();
                const auto view = hasu::present(question);
                displayItems.append(QVariantMap{
                        {QStringLiteral("title"), view.title},
                        {QStringLiteral("body"), view.body},
                        {QStringLiteral("type"), view.type},
                        {QStringLiteral("choices"), view.choices},
                        {QStringLiteral("exam"), view.exam},
                        {QStringLiteral("section"), view.section},
                        {QStringLiteral("topic"), view.topic}});
                QJsonValue answerKey;
                for (const auto *key : {"correct", "answer", "correctAnswer", "correct_answer",
                                        "correctIndices", "correct_indices"}) {
                    if (question.contains(QLatin1String(key))) {
                        answerKey = question.value(QLatin1String(key));
                        break;
                    }
                }
                answerKeys.append(jsonValueText(answerKey));
            }
            review.insert(QStringLiteral("displayItems"), displayItems);
            review.insert(QStringLiteral("answerKeys"), answerKeys);
            emit reviewLoaded(id, true, review, {});
        }
        updateBusy();
        return;
    }

    auto found = reviewJobs_.find(id);
    if (found == reviewJobs_.end())
        return;
    const auto request = found.value();
    reviewJobs_.erase(found);
    if (!currentWorkspace(request.workspacePath)) {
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
    const bool busy = job_ != 0 || !reviewJobs_.isEmpty() || !reviewPageJobs_.isEmpty();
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
    const auto reviewIds = reviewPageJobs_.keys();
    for (const auto id : reviewIds) {
        reviewPageJobs_.remove(id);
        worker_->cancel(id);
        emit reviewLoaded(id, false, {},
                          tr("The workspace changed before historical review loaded."));
    }
}

bool HistoryModel::currentWorkspace(const QString &path) const {
    return workspace_ && workspace_->isOpen() && workspace_->path() == path;
}
