#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

class KernelWorker;
class Workspace;

class StudyCollections : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    enum Role { IdRole = Qt::UserRole + 1, CountRole };
    Q_ENUM(Role)

    StudyCollections(KernelWorker *worker, Workspace *workspace, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return sets_.size(); }
    bool loaded() const { return loaded_; }
    bool busy() const { return busy_; }
    QString error() const { return error_; }

    Q_INVOKABLE quint64 reload();
    Q_INVOKABLE quint64 open(const QString &id);
    Q_INVOKABLE quint64 save(const QString &id, const QVariantList &rowIds);
    Q_INVOKABLE quint64 remove(const QString &id);
    Q_INVOKABLE QVariantMap at(int index) const;
    Q_INVOKABLE int indexOfId(const QString &id) const;
    Q_INVOKABLE void clearError();

signals:
    void changed();
    void loadedChanged();
    void busyChanged();
    void operationFinished(quint64 jobId, const QString &operation, const QString &id,
                           bool ok, const QVariantMap &result, const QVariantList &rows,
                           const QString &error);

private:
    enum class Operation { Reload, Open, Save, Remove };
    enum class MemberPhase { Membership, ActiveRows, DeletedRows };
    struct Entry { QString id; int count = 0; };
    struct Request {
        Operation operation;
        QString workspacePath;
        QString id;
        MemberPhase memberPhase = MemberPhase::Membership;
        QStringList memberRows;
        QHash<QString, QVariantMap> memberDetails;
        qint64 after = 0;
    };

    void handleFinished(quint64 jobId, bool ok, const QJsonDocument &document,
                        const QString &error);
    void reset();
    void updateBusy();
    void setError(const QString &error);
    void setSets(const QJsonArray &sets);
    quint64 fetchMembers(const Request &request);
    void emitFinished(quint64 jobId, Operation operation, const QString &id, bool ok,
                      const QVariantMap &result = {}, const QVariantList &rows = {},
                      const QString &error = {});

    KernelWorker *worker_;
    Workspace *workspace_;
    QVector<Entry> sets_;
    QHash<quint64, Request> requests_;
    QString error_;
    bool loaded_ = false;
    bool busy_ = false;
};