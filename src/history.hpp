#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QVector>

class KernelWorker;
class Workspace;

// Completed attempts as returned by attempt.history. Newest first for display.
// Detailed review uses the same result, responses and row IDs Kernel persisted.
class HistoryModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    enum Role {
        SessionRole = Qt::UserRole + 1,
        WhenRole,
        WhenMsRole,
        PointsRole,
        MaxPointsRole,
        CorrectRole,
        TotalRole,
        PendingRole,
        SummaryRole,
        DataRole
    };
    Q_ENUM(Role)

    HistoryModel(KernelWorker *worker, const Workspace *workspace, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return rows_.size(); }
    bool loaded() const { return loaded_; }
    bool busy() const { return busy_; }
    QString error() const { return error_; }

    Q_INVOKABLE void load();
    Q_INVOKABLE void reset();
    Q_INVOKABLE QVariantMap at(int index) const;
    Q_INVOKABLE quint64 rate(qint64 row, const QString &rating);

signals:
    void changed();
    void loadedChanged();
    void busyChanged();
    void reviewCompleted(quint64 jobId, const QVariantMap &result);

private:
    struct Entry {
        qint64 session = 0;
        qint64 whenMs = 0;
        double points = 0;
        double maxPoints = 0;
        int correct = 0;
        int total = 0;
        int pending = 0;
        QJsonObject result;
        QJsonArray responses;
        QJsonArray rows;
    };

    struct ReviewRequest {
        QString workspacePath;
    };

    void handleFinished(quint64 id, bool ok, const QJsonDocument &document, const QString &error);
    void updateBusy();
    void cancelReviews();
    void setHistory(const QJsonArray &history);

    KernelWorker *worker_;
    const Workspace *workspace_;
    QVector<Entry> rows_;
    QHash<quint64, ReviewRequest> reviewJobs_;
    QString error_;
    bool loaded_ = false;
    bool busy_ = false;
    quint64 job_ = 0;
};
