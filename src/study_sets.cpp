#include "study_sets.hpp"

#include "kernel_worker.hpp"
#include "workspace.hpp"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonValue>
#include <QSet>
#include <QUuid>

namespace {

QString joinTypes(const QJsonArray &types) {
    QStringList names;
    for (const auto &type : types) {
        if (type.isString() && !type.toString().isEmpty())
            names.append(type.toString());
    }
    return names.join(QStringLiteral(", "));
}

QString describe(const QJsonObject &payload, int count, const QString &types) {
    QStringList parts;
    parts.append(QStringLiteral("%1 question%2").arg(count).arg(count == 1 ? QString() : QStringLiteral("s")));
    if (!types.isEmpty())
        parts.append(types);
    if (payload.contains(QStringLiteral("section")) && payload.value(QStringLiteral("section")).isString())
        parts.append(payload.value(QStringLiteral("section")).toString());
    return parts.join(QStringLiteral(" · "));
}

} // namespace

StudySets::StudySets(KernelWorker *worker, Workspace *workspace, QObject *parent)
    : QAbstractListModel(parent), worker_(worker), workspace_(workspace) {
    connect(worker_, &KernelWorker::finished, this, &StudySets::handleFinished);
    connect(workspace_, &Workspace::closed, this, [this] { reset(); });
}

int StudySets::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : rows_.size(); }

QVariant StudySets::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rows_.size())
        return {};
    const auto &entry = rows_.at(index.row());
    switch (role) {
    case IdRole:
        return entry.id;
    case NameRole:
        return entry.name;
    case CountRole:
        return entry.count;
    case ModeRole:
        return entry.mode;
    case TypesRole:
        return entry.types;
    case SummaryRole:
        return entry.summary;
    case PayloadRole:
        return entry.payload.toVariantMap();
    case FormatRole:
        return entry.portable ? QStringLiteral("portable") : QStringLiteral("native");
    default:
        return {};
    }
}

QHash<int, QByteArray> StudySets::roleNames() const {
    return {{IdRole, "id"},         {NameRole, "name"},       {CountRole, "count"},
            {ModeRole, "mode"},     {TypesRole, "types"},     {SummaryRole, "summary"},
            {PayloadRole, "payload"}, {FormatRole, "format"}};
}

quint64 StudySets::reload() {
    if (!workspace_ || !workspace_->isOpen()) {
        setError(tr("Open a workspace before loading study sets."));
        return 0;
    }
    if (profileJob_)
        cancelRequest(profileJob_, tr("Study-set list was refreshed."));
    error_.clear();
    const auto path = workspace_->path();
    profileJob_ = worker_->submit(KernelWorker::Task::Profiles, path);
    requests_.insert(profileJob_, {Operation::Reload, path, {}});
    updateBusy();
    emit changed();
    return profileJob_;
}

void StudySets::setProfiles(const QJsonArray &profiles) {
    beginResetModel();
    rows_.clear();
    for (const auto &value : profiles) {
        const auto payload = value.toObject();
        Entry entry;
        entry.payload = payload;
        entry.portable = payload.contains(QStringLiteral("format"));
        entry.id = payload.value(QStringLiteral("id")).toString();
        entry.name = payload.value(QStringLiteral("name")).toString();
        if (entry.name.isEmpty())
            entry.name = entry.id;
        entry.count = payload.value(QStringLiteral("count")).toInt(1);
        entry.mode = payload.value(QStringLiteral("mode")).toString(
            payload.value(QStringLiteral("domainMode")).toString(QStringLiteral("equal")));
        entry.types = joinTypes(payload.value(QStringLiteral("types")).toArray());
        entry.summary = describe(payload, entry.count, entry.types);
        rows_.append(entry);
    }
    endResetModel();
    emit changed();
}

quint64 StudySets::save(const QVariantMap &payload) {
    if (!workspace_ || !workspace_->isOpen() || workspace_->busy()) {
        setError(tr("Open a workspace before saving a study set."));
        return 0;
    }
    auto object = QJsonObject::fromVariantMap(payload);
    auto id = object.value(QStringLiteral("id")).toString();
    if (id.trimmed().isEmpty()) {
        id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        object.insert(QStringLiteral("id"), id);
    }
    if (object.value(QStringLiteral("name")).toString().trimmed().isEmpty())
        object.insert(QStringLiteral("name"), tr("Study set"));
    return saveProfile(object, Operation::Save);
}

quint64 StudySets::importProfile(const QUrl &url) {
    if (!workspace_ || !workspace_->isOpen() || workspace_->busy()) {
        setError(tr("Open a workspace before importing a study set."));
        return 0;
    }
    if (!url.isLocalFile()) {
        setError(tr("Choose a local profile file."));
        return 0;
    }
    QFile file(url.toLocalFile());
    constexpr qint64 maximum = 1024 * 1024;
    if (!file.open(QIODevice::ReadOnly) || QFileInfo(file).size() > maximum) {
        setError(tr("Could not read the profile file."));
        return 0;
    }
    const auto bytes = file.read(maximum + 1);
    if (file.error() != QFile::NoError || bytes.size() > maximum) {
        setError(tr("Could not read the profile file."));
        return 0;
    }
    const auto document = QJsonDocument::fromJson(bytes);
    if (!document.isObject()) {
        setError(tr("The profile file is not a JSON object."));
        return 0;
    }
    auto payload = document.object().toVariantMap();
    if (payload.value(QStringLiteral("id")).toString().isEmpty())
        payload.insert(QStringLiteral("id"), QUuid::createUuid().toString(QUuid::WithoutBraces));
    if (payload.value(QStringLiteral("name")).toString().isEmpty())
        payload.insert(QStringLiteral("name"), tr("Imported study set"));
    return saveProfile(QJsonObject::fromVariantMap(payload), Operation::Import);
}

quint64 StudySets::previewAllocation(int total, const QString &mode, const QVariantList &groups) {
    cancelAllocation();
    if (!workspace_ || !workspace_->isOpen() || workspace_->busy()) {
        setError(tr("Open a workspace to preview allocation."));
        return 0;
    }
    QJsonObject request{{QStringLiteral("total"), total}, {QStringLiteral("mode"), mode}};
    const auto array = QJsonArray::fromVariantList(groups);
    request.insert(QStringLiteral("groups"), array);
    if (mode == QStringLiteral("weighted")) {
        QJsonArray weights;
        for (const auto &group : array) {
            const auto object = group.toObject();
            auto weight = object.value(QStringLiteral("weight")).toInt(1);
            if (weight < 0)
                weight = 0;
            weights.append(weight);
        }
        request.insert(QStringLiteral("weights"), weights);
    }
    const auto path = workspace_->path();
    allocationJob_ = worker_->submit(KernelWorker::Task::AllocateBlueprint, path,
                                     QJsonDocument(request));
    requests_.insert(allocationJob_, {Operation::Allocation, path, {}});
    updateBusy();
    return allocationJob_;
}

void StudySets::cancelAllocation() {
    if (allocationJob_)
        cancelRequest(allocationJob_, tr("Allocation preview canceled."));
}

QVariantMap StudySets::at(int index) const {
    if (index < 0 || index >= rows_.size())
        return {};
    return rows_.at(index).payload.toVariantMap();
}

int StudySets::indexOfId(const QString &id) const {
    for (int i = 0; i < rows_.size(); ++i) {
        if (rows_.at(i).id == id)
            return i;
    }
    return -1;
}

void StudySets::clearError() {
    if (error_.isEmpty())
        return;
    error_.clear();
    emit changed();
}

quint64 StudySets::saveProfile(const QJsonObject &payload, Operation operation) {
    const auto path = workspace_->path();
    const auto id = payload.value(QStringLiteral("id")).toString();
    const auto job = worker_->submit(KernelWorker::Task::SaveProfile, path,
                                     QJsonDocument(payload));
    requests_.insert(job, {operation, path, id});
    error_.clear();
    updateBusy();
    emit changed();
    return job;
}

void StudySets::handleFinished(quint64 id, bool ok, const QJsonDocument &document,
                               const QString &error) {
    auto found = requests_.find(id);
    if (found == requests_.end())
        return;
    const auto request = found.value();
    requests_.erase(found);
    if (profileJob_ == id)
        profileJob_ = 0;
    if (allocationJob_ == id)
        allocationJob_ = 0;

    const bool currentWorkspace = workspace_ && workspace_->isOpen()
                                  && workspace_->path() == request.workspacePath;
    if (!currentWorkspace) {
        const auto message = tr("The workspace changed before this request completed.");
        switch (request.operation) {
        case Operation::Reload:
            emit reloadFinished(id, false);
            break;
        case Operation::Save:
            emit saveFinished(id, {{QStringLiteral("ok"), false},
                                   {QStringLiteral("error"), message}});
            break;
        case Operation::Import:
            emit importFinished(id, {{QStringLiteral("ok"), false},
                                     {QStringLiteral("error"), message}});
            break;
        case Operation::Allocation:
            emit allocationFinished(id, false, {}, message);
            break;
        }
        updateBusy();
        return;
    }

    if (!ok) {
        setError(error);
        switch (request.operation) {
        case Operation::Reload:
            emit reloadFinished(id, false);
            break;
        case Operation::Save:
            emit saveFinished(id, {{QStringLiteral("ok"), false},
                                   {QStringLiteral("error"), error_}});
            break;
        case Operation::Import:
            emit importFinished(id, {{QStringLiteral("ok"), false},
                                     {QStringLiteral("error"), error_}});
            break;
        case Operation::Allocation:
            emit allocationFinished(id, false, {}, error_);
            break;
        }
        updateBusy();
        return;
    }

    error_.clear();
    switch (request.operation) {
    case Operation::Reload: {
        setProfiles(document.array());
        if (!loaded_) {
            loaded_ = true;
            emit loadedChanged();
        }
        emit reloadFinished(id, true);
        break;
    }
    case Operation::Save:
    case Operation::Import: {
        const QVariantMap result{{QStringLiteral("ok"), true},
                                 {QStringLiteral("id"), request.profileId}};
        emit saved(request.profileId);
        if (request.operation == Operation::Save)
            emit saveFinished(id, result);
        else
            emit importFinished(id, result);
        reload();
        break;
    }
    case Operation::Allocation:
        emit allocationFinished(id, true, document.array().toVariantList(), {});
        break;
    }
    updateBusy();
    emit changed();
}

void StudySets::cancelRequest(quint64 id, const QString &message) {
    auto found = requests_.find(id);
    if (found == requests_.end())
        return;
    const auto request = found.value();
    requests_.erase(found);
    worker_->cancel(id);
    if (profileJob_ == id)
        profileJob_ = 0;
    if (allocationJob_ == id)
        allocationJob_ = 0;
    switch (request.operation) {
    case Operation::Reload:
        emit reloadFinished(id, false);
        break;
    case Operation::Save:
        emit saveFinished(id, {{QStringLiteral("ok"), false},
                               {QStringLiteral("error"), message}});
        break;
    case Operation::Import:
        emit importFinished(id, {{QStringLiteral("ok"), false},
                                 {QStringLiteral("error"), message}});
        break;
    case Operation::Allocation:
        emit allocationFinished(id, false, {}, message);
        break;
    }
    updateBusy();
}

void StudySets::cancelPending() {
    const auto ids = requests_.keys();
    for (const auto id : ids)
        cancelRequest(id, tr("The workspace changed before this request completed."));
}

void StudySets::reset() {
    cancelPending();
    beginResetModel();
    rows_.clear();
    endResetModel();
    error_.clear();
    if (loaded_) {
        loaded_ = false;
        emit loadedChanged();
    }
    emit changed();
}

void StudySets::updateBusy() {
    const bool busy = !requests_.isEmpty();
    if (busy_ == busy)
        return;
    busy_ = busy;
    emit busyChanged();
}

void StudySets::setError(const QString &error) {
    error_ = error;
    emit changed();
}
