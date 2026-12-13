#pragma once

#include <QObject>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <hasu_kernel.h>

class Study final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QUrl workspaceDirectory READ workspaceDirectory NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(int questionCount READ questionCount NOTIFY changed)
    Q_PROPERTY(QVariantMap question READ question NOTIFY changed)
    Q_PROPERTY(QVariantMap result READ result NOTIFY changed)
public:
    explicit Study(const QString &directory, QObject *parent = nullptr);
    ~Study() override;
    QString error() const { return error_; }
    int questionCount() const { return count_; }
    QVariantMap question() const { return question_; }
    QVariantMap result() const { return result_; }
    QUrl workspaceDirectory() const { return directory_; }
    Q_INVOKABLE bool openWorkspace(const QUrl &directory);
    Q_INVOKABLE bool importFile(const QUrl &url);
    Q_INVOKABLE bool start();
    Q_INVOKABLE bool complete(const QVariantList &selection);
signals:
    void changed();
private:
    QVariant call(const char *operation, const QVariant &request);
    QUrl directory_;
    hasu_workspace *workspace_ = nullptr;
    QString error_;
    int count_ = 0;
    qint64 session_ = 0;
    QVariantMap question_;
    QVariantMap result_;
};
