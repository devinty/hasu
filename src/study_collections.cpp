#include "study_collections.hpp"

#include "presentation.hpp"
#include "kernel_worker.hpp"
#include "workspace.hpp"

#include <QJsonArray>
#include <QJsonObject>

StudyCollections::StudyCollections(KernelWorker *worker, Workspace *workspace, QObject *parent)
    : QAbstractListModel(parent), worker_(worker), workspace_(workspace) {
    connect(worker_, &KernelWorker::finished, this, &StudyCollections::handleFinished);
    connect(workspace_, &Workspace::closed, this, &StudyCollections::reset);
}

int StudyCollections::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : sets_.size();
}

QVariant StudyCollections::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= sets_.size())
        return {};
    const auto &entry = sets_.at(index.row());
    switch (role) {
    case IdRole:
        return entry.id;
    case CountRole:
        return entry.count;
    default:
        return {};
    }
}

QHash<int, QByteArray> StudyCollections::roleNames() const {
    return {{IdRole, "id"}, {CountRole, "count"}};
}

quint64 StudyCollections::reload() {
    if (!workspace_ || !workspace_->isOpen() || workspace_->busy()) {
        setError(tr("Open a workspace before loading question collections."));
        return 0;
    }
    error_.clear();
    const auto path = workspace_->path();
    const auto jobId = worker_->submitCall(QStringLiteral("study.list"), path,
                                           QJsonDocument(QJsonObject{}));
    requests_.insert(jobId, {Operation::Reload, path, {}});
    updateBusy();
    emit changed();
    return jobId;
}

quint64 StudyCollections::open(const QString &id) {
    if (!workspace_ || !workspace_->isOpen() || workspace_->busy() || id.trimmed().isEmpty()) {
        setError(tr("Choose a saved question collection in an open workspace."));
        return 0;
    }
    const auto path = workspace_->path();
    const auto jobId = worker_->submitCall(
            QStringLiteral("study.get"), path,
            QJsonDocument(QJsonObject{{QStringLiteral("id"), id}}));
    Request request{Operation::Open, path, id};
    requests_.insert(jobId, request);
    error_.clear();
    updateBusy();
    emit changed();
    return jobId;
}

quint64 StudyCollections::save(const QString &id, const QVariantList &rowIds) {
    if (!workspace_ || !workspace_->isOpen() || workspace_->busy() || id.trimmed().isEmpty()) {
        setError(tr("Enter a collection name and open a workspace."));
        return 0;
    }
    QJsonArray rows;
    for (const auto &value : rowIds) {
        bool valid = false;
        const auto row = value.toString().toLongLong(&valid);
        if (!valid || row < 0) {
            setError(tr("A collection contains an invalid question row identifier."));
            return 0;
        }
        rows.append(QJsonValue(row));
    }
    const auto path = workspace_->path();
    const QJsonObject request{{QStringLiteral("id"), id}, {QStringLiteral("rows"), rows}};
    const auto jobId = worker_->submitCall(QStringLiteral("study.save"), path,
                                           QJsonDocument(request));
    requests_.insert(jobId, {Operation::Save, path, id});
    error_.clear();
    updateBusy();
    emit changed();
    return jobId;
}

quint64 StudyCollections::remove(const QString &id) {
    if (!workspace_ || !workspace_->isOpen() || workspace_->busy() || id.trimmed().isEmpty()) {
        setError(tr("Choose a saved collection to delete."));
        return 0;
    }
    const auto path = workspace_->path();
    const auto jobId = worker_->submitCall(
            QStringLiteral("study.delete"), path,
            QJsonDocument(QJsonObject{{QStringLiteral("id"), id}}));
    requests_.insert(jobId, {Operation::Remove, path, id});
    error_.clear();
    updateBusy();
    emit changed();
    return jobId;
}

QVariantMap StudyCollections::at(int index) const {
    if (index < 0 || index >= sets_.size())
        return {};
    const auto &entry = sets_.at(index);
    return {{QStringLiteral("id"), entry.id}, {QStringLiteral("count"), entry.count}};
}

int StudyCollections::indexOfId(const QString &id) const {
    for (int index = 0; index < sets_.size(); ++index) {
        if (sets_.at(index).id == id)
            return index;
    }
    return -1;
}

void StudyCollections::clearError() {
    if (error_.isEmpty())
        return;
    error_.clear();
    emit changed();
}

void StudyCollections::handleFinished(quint64 jobId, bool ok, const QJsonDocument &document,
                                      const QString &error) {
    const auto found = requests_.find(jobId);
    if (found == requests_.end())
        return;
    auto request = found.value();
    requests_.erase(found);
    const bool currentWorkspace = workspace_ && workspace_->isOpen()
                                  && workspace_->path() == request.workspacePath;
    if (!currentWorkspace) {
        emitFinished(jobId, request.operation, request.id, false, {}, {},
                     tr("The workspace changed before this request completed."));
        updateBusy();
        return;
    }
    if (!ok) {
        setError(error);
        emitFinished(jobId, request.operation, request.id, false, {}, {}, error_);
        updateBusy();
        return;
    }

    error_.clear();
    switch (request.operation) {
    case Operation::Reload:
        setSets(document.array());
        if (!loaded_) {
            loaded_ = true;
            emit loadedChanged();
        }
        emitFinished(jobId, request.operation, {}, true);
        break;
    case Operation::Open: {
        if (request.memberPhase == MemberPhase::Membership) {
            for (const auto &value : document.object().value(QStringLiteral("rows")).toArray())
                request.memberRows.append(QString::number(value.toInteger()));
            if (request.memberRows.isEmpty()) {
                emitFinished(jobId, request.operation, request.id, true, {}, {});
                break;
            }
            request.memberPhase = MemberPhase::ActiveRows;
            const auto nextJob = fetchMembers(request);
            if (!nextJob) {
                setError(tr("Could not load question details for this collection."));
                emitFinished(jobId, request.operation, request.id, false, {}, {}, error_);
                break;
            }
            requests_.insert(nextJob, request);
            return;
        }

        for (const auto &value : document.object().value(QStringLiteral("items")).toArray()) {
            const auto item = value.toObject();
            const auto row = QString::number(item.value(QStringLiteral("row")).toInteger());
            const auto question = item.value(QStringLiteral("question")).toObject();
            const auto context = item.value(QStringLiteral("context")).toObject();
            auto view = hasu::present(question);
            if (view.exam.isEmpty())
                view.exam = context.value(QStringLiteral("exam")).toString();
            if (view.section.isEmpty())
                view.section = context.value(QStringLiteral("section")).toString();
            if (view.topic.isEmpty())
                view.topic = context.value(QStringLiteral("topic")).toString();
            request.memberDetails.insert(
                    row, {{QStringLiteral("rowId"), row},
                          {QStringLiteral("title"), view.title},
                          {QStringLiteral("section"), view.section},
                          {QStringLiteral("topic"), view.topic},
                          {QStringLiteral("deleted"),
                           request.memberPhase == MemberPhase::DeletedRows},
                          {QStringLiteral("available"), true}});
        }
        const auto next = document.object().value(QStringLiteral("next"));
        if (!next.isNull() && !next.isUndefined()) {
            request.after = next.toInteger();
            const auto nextJob = fetchMembers(request);
            if (!nextJob) {
                setError(tr("Could not continue loading question details for this collection."));
                emitFinished(jobId, request.operation, request.id, false, {}, {}, error_);
                break;
            }
            requests_.insert(nextJob, request);
            return;
        }
        if (request.memberPhase == MemberPhase::ActiveRows) {
            request.memberPhase = MemberPhase::DeletedRows;
            request.after = 0;
            const auto nextJob = fetchMembers(request);
            if (!nextJob) {
                setError(tr("Could not check the collection trash state."));
                emitFinished(jobId, request.operation, request.id, false, {}, {}, error_);
                break;
            }
            requests_.insert(nextJob, request);
            return;
        }
        {
            QVariantList rows;
            rows.reserve(request.memberRows.size());
            for (const auto &row : request.memberRows) {
                auto detail = request.memberDetails.value(row);
                if (detail.isEmpty()) {
                    detail = {{QStringLiteral("rowId"), row},
                              {QStringLiteral("title"), tr("Unavailable question")},
                              {QStringLiteral("section"), QString{}},
                              {QStringLiteral("topic"), QString{}},
                              {QStringLiteral("deleted"), false},
                              {QStringLiteral("available"), false}};
                }
                rows.append(detail);
            }
            emitFinished(jobId, request.operation, request.id, true, {}, rows);
        }
        break;
    }
    case Operation::Save:
    case Operation::Remove:
        emitFinished(jobId, request.operation, request.id, true,
                     document.object().toVariantMap());
        reload();
        break;
    }
    updateBusy();
    emit changed();
}

void StudyCollections::reset() {
    for (auto it = requests_.cbegin(); it != requests_.cend(); ++it)
        worker_->cancel(it.key());
    requests_.clear();
    beginResetModel();
    sets_.clear();
    endResetModel();
    error_.clear();
    if (loaded_) {
        loaded_ = false;
        emit loadedChanged();
    }
    updateBusy();
    emit changed();
}

void StudyCollections::updateBusy() {
    const bool busy = !requests_.isEmpty();
    if (busy_ == busy)
        return;
    busy_ = busy;
    emit busyChanged();
}

void StudyCollections::setError(const QString &error) {
    error_ = error;
    emit changed();
}

void StudyCollections::setSets(const QJsonArray &sets) {
    beginResetModel();
    sets_.clear();
    sets_.reserve(sets.size());
    for (const auto &value : sets) {
        const auto object = value.toObject();
        Entry entry;
        entry.id = object.value(QStringLiteral("id")).toString();
        entry.count = object.value(QStringLiteral("count")).toInt();
        sets_.append(entry);
    }
    endResetModel();
    emit changed();
}

quint64 StudyCollections::fetchMembers(const Request &request) {
    QJsonObject query{{QStringLiteral("study"), request.id},
                      {QStringLiteral("deleted"),
                       request.memberPhase == MemberPhase::DeletedRows},
                      {QStringLiteral("limit"), 1000}};
    if (request.after > 0)
        query.insert(QStringLiteral("after"), QJsonValue(request.after));
    return worker_->submitCall(QStringLiteral("question.page"), request.workspacePath,
                               QJsonDocument(query));
}

void StudyCollections::emitFinished(quint64 jobId, Operation operation, const QString &id,
                                    bool ok, const QVariantMap &result,
                                    const QVariantList &rows, const QString &error) {
    QString operationName;
    switch (operation) {
    case Operation::Reload:
        operationName = QStringLiteral("reload");
        break;
    case Operation::Open:
        operationName = QStringLiteral("open");
        break;
    case Operation::Save:
        operationName = QStringLiteral("save");
        break;
    case Operation::Remove:
        operationName = QStringLiteral("remove");
        break;
    }
    emit operationFinished(jobId, operationName, id, ok, result, rows, error);
}