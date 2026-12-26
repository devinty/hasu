#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QJsonDocument>
#include <QStringList>
#include <QVector>

class KernelWorker;
class Workspace;

class DueReviews : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    enum Role {
        RowIdRole = Qt::UserRole + 1,
        TitleRole,
        BodyRole,
        TypeRole,
        ChoicesRole,
        DueRole,
        IntervalRole
    };
    Q_ENUM(Role)

    DueReviews(KernelWorker *worker, Workspace *workspace, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return rows_.size(); }
    bool loaded() const { return loaded_; }
    bool busy() const { return busy_; }
    QString error() const { return error_; }

    Q_INVOKABLE void reload();
    Q_INVOKABLE QVariantMap at(int index) const;
    Q_INVOKABLE QVariantList rowIds() const;
    Q_INVOKABLE void clearError();

signals:
    void changed();
    void loadedChanged();
    void busyChanged();

private:
    struct Entry {
        QString rowId;
        QString title;
        QString body;
        QString type;
        QStringList choices;
        QString due;
        int interval = 0;
    };

    void reset();
    void setRows(const QJsonArray &rows);
    void setError(const QString &error);

    KernelWorker *worker_;
    Workspace *workspace_;
    QVector<Entry> rows_;
    QString error_;
    QString workspacePath_;
    quint64 job_ = 0;
    bool loaded_ = false;
    bool busy_ = false;
};