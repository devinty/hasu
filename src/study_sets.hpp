#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

class KernelWorker;
class Workspace;

// Saved examination configurations ("study sets"). Kernel owns validation and
// persistence; this model lists profile payloads and delegates allocation
// previews to blueprint.allocate. Kernel ABI 1 has no profile delete operation.
class StudySets : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        NameRole,
        CountRole,
        ModeRole,
        TypesRole,
        SummaryRole,
        PayloadRole,
        FormatRole
    };
    Q_ENUM(Role)

    StudySets(KernelWorker *worker, Workspace *workspace, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return rows_.size(); }
    bool loaded() const { return loaded_; }
    QString error() const { return error_; }
    bool busy() const { return busy_; }

    Q_INVOKABLE quint64 reload();
    Q_INVOKABLE quint64 save(const QVariantMap &payload);
    Q_INVOKABLE quint64 importProfile(const QUrl &url);
    Q_INVOKABLE quint64 previewAllocation(int total, const QString &mode, const QVariantList &groups);
    Q_INVOKABLE void cancelAllocation();
    Q_INVOKABLE QVariantMap at(int index) const;
    Q_INVOKABLE int indexOfId(const QString &id) const;
    Q_INVOKABLE void clearError();

signals:
    void changed();
    void loadedChanged();
    void busyChanged();
    void saved(const QString &id);
    void reloadFinished(quint64 jobId, bool ok);
    void saveFinished(quint64 jobId, const QVariantMap &result);
    void importFinished(quint64 jobId, const QVariantMap &result);
    void allocationFinished(quint64 jobId, bool ok, const QVariantList &counts,
                            const QString &error);

private:
    enum class Operation { Reload, Save, Import, Allocation };

    struct Entry {
        QString id;
        QString name;
        int count = 0;
        QString mode;
        QString types;
        QString summary;
        QJsonObject payload;
        bool portable = false;
    };

    struct PendingRequest {
        Operation operation;
        QString workspacePath;
        QString profileId;
    };

    void setProfiles(const QJsonArray &profiles);
    void handleFinished(quint64 id, bool ok, const QJsonDocument &document, const QString &error);
    void cancelRequest(quint64 id, const QString &message);
    void cancelPending();
    void updateBusy();
    void setError(const QString &error);
    void reset();
    quint64 saveProfile(const QJsonObject &payload, Operation operation);

    KernelWorker *worker_;
    Workspace *workspace_;
    QVector<Entry> rows_;
    QHash<quint64, PendingRequest> requests_;
    QString error_;
    quint64 profileJob_ = 0;
    quint64 allocationJob_ = 0;
    bool loaded_ = false;
    bool busy_ = false;
};
