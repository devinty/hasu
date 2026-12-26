#pragma once

#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>

class KernelWorker;
class Workspace;

// Interactive examination controller. Kernel selects and scores; Desktop walks
// the delivered questions, collects responses and submits them once. No timing
// limit is enforced because Kernel ABI 1 does not expose timed sessions.
class Exam : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool completed READ completed NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(int index READ index NOTIFY changed)
    Q_PROPERTY(int total READ total NOTIFY changed)
    Q_PROPERTY(int answeredCount READ answeredCount NOTIFY changed)
    Q_PROPERTY(QVariantMap current READ current NOTIFY changed)
    Q_PROPERTY(QVariantMap result READ result NOTIFY changed)
    Q_PROPERTY(QVariantList delivered READ delivered NOTIFY changed)
    Q_PROPERTY(QVariantList reviewItems READ reviewItems NOTIFY changed)
    Q_PROPERTY(qint64 elapsedMs READ elapsedMs NOTIFY changed)
    Q_PROPERTY(QString settingsSummary READ settingsSummary NOTIFY changed)
    Q_PROPERTY(bool reviewSession READ reviewSession NOTIFY changed)
    Q_PROPERTY(QStringList reviewRows READ reviewRows NOTIFY changed)
public:
    Exam(KernelWorker *worker, const Workspace *workspace, QObject *parent = nullptr);

    bool active() const { return running_; }
    bool busy() const { return busy_; }
    bool completed() const { return !result_.isEmpty(); }
    QString error() const { return error_; }
    int index() const { return index_; }
    int total() const { return items_.size(); }
    int answeredCount() const;
    QVariantMap current() const;
    QVariantMap result() const { return result_; }
    QVariantList delivered() const;
    QVariantList reviewItems() const;
    qint64 elapsedMs() const { return elapsedMs_; }
    QString settingsSummary() const;
    bool reviewSession() const { return reviewSession_; }
    QStringList reviewRows() const { return reviewRows_; }

    Q_INVOKABLE void configure(const QVariantMap &settings);
    Q_INVOKABLE void start();
    Q_INVOKABLE void startPractice(const QVariantList &rowIds);
    Q_INVOKABLE void startReview(const QVariantList &rowIds);
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void goTo(int index);
    Q_INVOKABLE void toggleChoice(int choice);
    Q_INVOKABLE void setTyped(const QString &text);
    Q_INVOKABLE void setConfidence(const QString &confidence);
    Q_INVOKABLE void submit();
    Q_INVOKABLE void reset();
    Q_INVOKABLE void clearError();
    Q_INVOKABLE bool answeredAt(int index) const;

signals:
    void changed();
    void busyChanged();
    void started();
    void sessionCompleted(qint64 session);
    void failed(const QString &error);

private:
    struct Item {
        QJsonObject view;
        QVariantList selection;
        QString typed;
        QString confidence;
    };

    bool itemAnswered(const Item &item) const;
    bool isChoice(const Item &item) const;
    QStringList choiceLabels(const Item &item) const;
    void startRequest(const QJsonDocument &payload, bool practice, bool reviewSession);
    void setError(const QString &error);

    KernelWorker *worker_;
    const Workspace *workspace_;
    QVector<Item> items_;
    QVariantMap settings_;
    QVariantMap result_;
    QString error_;
    int index_ = 0;
    bool running_ = false;
    bool busy_ = false;
    qint64 session_ = 0;
    bool practice_ = false;
    bool reviewSession_ = false;
    QStringList reviewRows_;
    quint64 job_ = 0;
    QTimer tick_;
    QElapsedTimer elapsed_;
    qint64 elapsedMs_ = 0;
};
