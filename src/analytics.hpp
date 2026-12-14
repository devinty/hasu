#pragma once

#include <QJsonObject>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>

class KernelWorker;
class Workspace;

// learning.analytics projection plus presentation-only percentages. Kernel
// computes every count; Desktop never recomputes mastery or retention policy.
class Analytics : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap data READ data NOTIFY changed)
    Q_PROPERTY(QVariantList confidence READ confidence NOTIFY changed)
    Q_PROPERTY(bool loaded READ loaded NOTIFY loadedChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(double accuracy READ accuracy NOTIFY changed)
    Q_PROPERTY(double retentionRate READ retentionRate NOTIFY changed)
    Q_PROPERTY(int graded READ graded NOTIFY changed)
    Q_PROPERTY(int attemptedRows READ attemptedRows NOTIFY changed)
    Q_PROPERTY(int mastered READ mastered NOTIFY changed)
    Q_PROPERTY(int retentionGraded READ retentionGraded NOTIFY changed)
public:
    Analytics(KernelWorker *worker, const Workspace *workspace, QObject *parent = nullptr);

    QVariantMap data() const { return data_; }
    QVariantList confidence() const { return confidence_; }
    bool loaded() const { return loaded_; }
    bool busy() const { return busy_; }
    QString error() const { return error_; }
    double accuracy() const { return accuracy_; }
    double retentionRate() const { return retentionRate_; }
    int graded() const { return graded_; }
    int attemptedRows() const { return attemptedRows_; }
    int mastered() const { return mastered_; }
    int retentionGraded() const { return retentionGraded_; }

    Q_INVOKABLE void load();
    Q_INVOKABLE void reset();

signals:
    void changed();
    void loadedChanged();
    void busyChanged();

private:
    void setData(const QJsonObject &data);

    KernelWorker *worker_;
    const Workspace *workspace_;
    QVariantMap data_;
    QVariantList confidence_;
    QString error_;
    bool loaded_ = false;
    bool busy_ = false;
    double accuracy_ = 0;
    double retentionRate_ = 0;
    int graded_ = 0;
    int attemptedRows_ = 0;
    int mastered_ = 0;
    int retentionGraded_ = 0;
    quint64 job_ = 0;
};
