#pragma once

#include <QHash>
#include <QJsonDocument>
#include <QMutex>
#include <QQueue>
#include <QThread>
#include <QWaitCondition>
#include <atomic>
#include <memory>

namespace hasu {
class Client;
}

// Owns the sole Kernel handle on a dedicated thread and serializes every
// workspace lifecycle and operation request through one queue.
class KernelWorker : public QThread {
    Q_OBJECT
public:
    enum class Task {
        Compatibility,
        OpenWorkspace,
        CloseWorkspace,
        Import,
        Export,
        Bank,
        History,
        Analytics,
        StartExam,
        CompleteExam,
        Summary,
        Duplicates,
        Profiles,
        SaveProfile,
        AllocateBlueprint,
        RecordReview,
        KernelCall
    };
    Q_ENUM(Task)

    explicit KernelWorker(QObject *parent = nullptr);
    ~KernelWorker() override;

    quint64 submit(Task task, const QString &workspaceDirectory,
                   const QJsonDocument &payload = {}, const QString &filePath = {},
                   qint64 limit = 0, const QString &operation = {});
    quint64 submitCall(const QString &operation, const QString &workspaceDirectory,
                       const QJsonDocument &payload = {});
    void cancel(quint64 id);
    void stop();

    static constexpr qint64 ImportLimit = 32 * 1024 * 1024;

signals:
    void progress(quint64 id, qint64 completed, qint64 total);
    void finished(quint64 id, bool ok, const QJsonDocument &document, const QString &error);

protected:
    void run() override;

private:
    struct Request {
        quint64 id = 0;
        Task task = Task::Bank;
        QString workspaceDirectory;
        QString filePath;
        QString operation;
        QJsonDocument payload;
        qint64 limit = 0;
    };
    struct Job {
        Request request;
        std::shared_ptr<std::atomic_bool> cancelled;
    };

    void execute(const Job &job, hasu::Client &client, QString &activeWorkspaceDirectory);

    QMutex mutex_;
    QWaitCondition wait_;
    QQueue<Job> queue_;
    QHash<quint64, std::shared_ptr<std::atomic_bool>> cancelled_;
    std::atomic_bool stopping_{false};
    quint64 nextId_ = 1;
};
