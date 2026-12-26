#include "due_reviews.hpp"

#include "kernel_worker.hpp"
#include "presentation.hpp"
#include "workspace.hpp"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QLocale>

DueReviews::DueReviews(KernelWorker *worker, Workspace *workspace, QObject *parent)
    : QAbstractListModel(parent), worker_(worker), workspace_(workspace) {
    connect(worker_, &KernelWorker::finished, this,
            [this](quint64 id, bool ok, const QJsonDocument &document, const QString &error) {
                if (id != job_)
                    return;
                job_ = 0;
                busy_ = false;
                emit busyChanged();
                if (!workspace_ || !workspace_->isOpen() || workspace_->path() != workspacePath_) {
                    error_ = tr("The workspace changed before the due queue loaded.");
                } else if (!ok) {
                    error_ = error;
                } else {
                    error_.clear();
                    setRows(document.array());
                    if (!loaded_) {
                        loaded_ = true;
                        emit loadedChanged();
                    }
                }
                emit changed();
            });
    connect(workspace_, &Workspace::closed, this, &DueReviews::reset);
}

int DueReviews::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : rows_.size();
}

QVariant DueReviews::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rows_.size())
        return {};
    const auto &entry = rows_.at(index.row());
    switch (role) {
    case RowIdRole:
        return entry.rowId;
    case TitleRole:
        return entry.title;
    case BodyRole:
        return entry.body;
    case TypeRole:
        return entry.type;
    case ChoicesRole:
        return entry.choices;
    case DueRole:
        return entry.due;
    case IntervalRole:
        return entry.interval;
    default:
        return {};
    }
}

QHash<int, QByteArray> DueReviews::roleNames() const {
    return {{RowIdRole, "rowId"}, {TitleRole, "title"}, {BodyRole, "body"},
            {TypeRole, "type"}, {ChoicesRole, "choices"},
            {DueRole, "due"}, {IntervalRole, "interval"}};
}

void DueReviews::reload() {
    if (job_) {
        worker_->cancel(job_);
        job_ = 0;
        if (busy_) {
            busy_ = false;
            emit busyChanged();
        }
    }
    if (!workspace_ || !workspace_->isOpen() || workspace_->busy()) {
        setError(tr("Open a workspace before loading scheduled reviews."));
        return;
    }
    workspacePath_ = workspace_->path();
    const QJsonObject request{{QStringLiteral("now"), QDateTime::currentMSecsSinceEpoch()},
                              {QStringLiteral("limit"), 1000}};
    job_ = worker_->submitCall(QStringLiteral("review.due"), workspacePath_,
                               QJsonDocument(request));
    if (job_ == 0) {
        setError(tr("The due review request could not be queued."));
        return;
    }
    error_.clear();
    busy_ = true;
    emit busyChanged();
    emit changed();
}

QVariantMap DueReviews::at(int index) const {
    if (index < 0 || index >= rows_.size())
        return {};
    const auto &entry = rows_.at(index);
    return {{QStringLiteral("rowId"), entry.rowId},
            {QStringLiteral("title"), entry.title},
            {QStringLiteral("body"), entry.body},
            {QStringLiteral("type"), entry.type},
            {QStringLiteral("choices"), entry.choices},
            {QStringLiteral("due"), entry.due},
            {QStringLiteral("interval"), entry.interval}};
}

QVariantList DueReviews::rowIds() const {
    QVariantList result;
    result.reserve(rows_.size());
    for (const auto &row : rows_)
        result.append(row.rowId);
    return result;
}

void DueReviews::clearError() {
    if (error_.isEmpty())
        return;
    error_.clear();
    emit changed();
}

void DueReviews::reset() {
    if (job_) {
        worker_->cancel(job_);
        job_ = 0;
    }
    beginResetModel();
    rows_.clear();
    endResetModel();
    workspacePath_.clear();
    error_.clear();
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

void DueReviews::setRows(const QJsonArray &rows) {
    beginResetModel();
    rows_.clear();
    rows_.reserve(rows.size());
    for (const auto &value : rows) {
        const auto object = value.toObject();
        const auto question = object.value(QStringLiteral("question")).toObject();
        const auto view = hasu::present(question);
        Entry entry;
        entry.rowId = QString::number(object.value(QStringLiteral("row")).toInteger());
        entry.title = view.title;
        entry.body = view.body;
        entry.type = view.type;
        entry.choices = view.choices;
        const auto schedule = object.value(QStringLiteral("schedule")).toObject();
        const auto due = schedule.value(QStringLiteral("due")).toInteger();
        entry.due = QLocale().toString(QDateTime::fromMSecsSinceEpoch(due).toLocalTime(),
                                       QLocale::ShortFormat);
        entry.interval = schedule.value(QStringLiteral("interval")).toInt();
        rows_.append(entry);
    }
    endResetModel();
    emit changed();
}

void DueReviews::setError(const QString &error) {
    error_ = error;
    emit changed();
}