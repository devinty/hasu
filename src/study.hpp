#pragma once

#include <QObject>
#include <QTemporaryDir>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <hasu_kernel.h>

class Study final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(int questionCount READ questionCount NOTIFY changed)
    Q_PROPERTY(QVariantMap question READ question NOTIFY changed)
    Q_PROPERTY(QVariantMap result READ result NOTIFY changed)
public:
    explicit Study(QObject *parent = nullptr);
    ~Study() override;
    QString error() const { return error_; }
    int questionCount() const { return count_; }
    QVariantMap question() const { return question_; }
    QVariantMap result() const { return result_; }
    Q_INVOKABLE bool importFile(const QUrl &url);
    Q_INVOKABLE bool start();
    Q_INVOKABLE bool complete(const QVariantList &selection);
signals:
    void changed();
private:
    QVariant call(const char *operation, const QVariant &request);
    QTemporaryDir directory_;
    hasu_workspace *workspace_ = nullptr;
    QString error_;
    int count_ = 0;
    qint64 session_ = 0;
    QVariantMap question_;
    QVariantMap result_;
};
