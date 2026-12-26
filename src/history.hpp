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
    Q_PROPERTY(int pageNumber READ pageNumber NOTIFY changed)
    Q_PROPERTY(bool canNextPage READ canNextPage NOTIFY changed)
    Q_PROPERTY(bool canPreviousPage READ canPreviousPage NOTIFY changed)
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
    int pageNumber() const { return pageCursorIndex_ + 1; }
    bool canNextPage() const { return canNextPage_; }
    bool canPreviousPage() const { return pageCursorIndex_ > 0; }
    bool loaded() const { return loaded_; }
    bool busy() const { return busy_; }
    QString error() const { return error_; }

    Q_INVOKABLE void load();
    Q_INVOKABLE void nextPage();
    Q_INVOKABLE void previousPage();
    Q_INVOKABLE void reset();
    Q_INVOKABLE QVariantMap at(int index) const;
    Q_INVOKABLE quint64 loadReview(const QString &sessionId);
    Q_INVOKABLE quint64 rate(const QString &rowId, const QString &rating);

signals:
    void changed();
    void loadedChanged();
    void busyChanged();
    void reviewCompleted(quint64 jobId, const QVariantMap &result);
    void reviewLoaded(quint64 jobId, bool ok, const QVariantMap &review,
                      const QString &error);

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
    };

    struct ReviewRequest {
        QString workspacePath;
    };

    void handleFinished(quint64 id, bool ok, const QJsonDocument &document, const QString &error);
    void updateBusy();
    void cancelReviews();
    void setHistory(const QJsonArray &history);
    bool currentWorkspace(const QString &path) const;

    KernelWorker *worker_;
    const Workspace *workspace_;
    QVector<Entry> rows_;
    QVector<qint64> pageCursors_{0};
    int pageCursorIndex_ = 0;
    qint64 nextCursor_ = 0;
    bool canNextPage_ = false;
    QHash<quint64, ReviewRequest> reviewJobs_;
    QHash<quint64, ReviewRequest> reviewPageJobs_;
    QString error_;
    bool loaded_ = false;
    bool busy_ = false;
    quint64 job_ = 0;
};
