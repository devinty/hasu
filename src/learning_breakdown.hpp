#pragma once

#include <QObject>
#include <QJsonDocument>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

class KernelWorker;
class Workspace;

class LearningBreakdown : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
    Q_PROPERTY(QString dimension READ dimension NOTIFY changed)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    LearningBreakdown(KernelWorker *worker, Workspace *workspace, QObject *parent = nullptr);

    QVariantList rows() const;
    QString dimension() const { return dimension_; }
    bool loaded() const { return loaded_; }
    bool busy() const { return busy_; }
    QString error() const { return error_; }

    Q_INVOKABLE void load(const QString &dimension);
    Q_INVOKABLE void clearError();

signals:
    void changed();
    void loadedChanged();
    void busyChanged();

private:
    struct Entry {
        QString label;
        int total = 0;
        int graded = 0;
        int correct = 0;
    };

    void reset();
    void setError(const QString &error);

    KernelWorker *worker_;
    Workspace *workspace_;
    QVector<Entry> rows_;
    QString dimension_;
    QString error_;
    QString workspacePath_;
    quint64 job_ = 0;
    bool loaded_ = false;
    bool busy_ = false;
};