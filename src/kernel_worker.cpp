#include "kernel_worker.hpp"

#include "kernel_client.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QMutexLocker>
#include <QSaveFile>

namespace {

struct Outcome {
    bool ok = false;
    QJsonDocument document;
    QString error;
};

QString databaseFor(const QString &directory) { return hasu::databasePath(directory); }

QString cleanWorkspacePath(const QString &directory) {
    return QDir::cleanPath(QFileInfo(directory).absoluteFilePath());
}

} // namespace

KernelWorker::KernelWorker(QObject *parent) : QThread(parent) {}

KernelWorker::~KernelWorker() { stop(); }

quint64 KernelWorker::submit(Task task, const QString &workspaceDirectory,
                             const QJsonDocument &payload, const QString &filePath,
                             qint64 limit, const QString &operation) {
    Job job;
    job.cancelled = std::make_shared<std::atomic_bool>(false);
    {
        QMutexLocker locker(&mutex_);
        job.request.id = nextId_++;
        job.request.task = task;
        job.request.workspaceDirectory = workspaceDirectory;
        job.request.payload = payload;
        job.request.filePath = filePath;
        job.request.limit = limit;
        job.request.operation = operation;
        cancelled_.insert(job.request.id, job.cancelled);
        queue_.enqueue(job);
    }
    stopping_.store(false, std::memory_order_relaxed);
    wait_.wakeOne();
    if (!isRunning())
        start();
    return job.request.id;
}

quint64 KernelWorker::submitCall(const QString &operation, const QString &workspaceDirectory,
                                 const QJsonDocument &payload) {
    return submit(Task::KernelCall, workspaceDirectory, payload, {}, 0, operation);
}

void KernelWorker::cancel(quint64 id) {
    QMutexLocker locker(&mutex_);
    if (auto found = cancelled_.find(id); found != cancelled_.end())
        found.value()->store(true, std::memory_order_relaxed);
}

void KernelWorker::stop() {
    stopping_.store(true, std::memory_order_relaxed);
    {
        QMutexLocker locker(&mutex_);
        for (const auto &cancelled : cancelled_)
            cancelled->store(true, std::memory_order_relaxed);
        queue_.clear();
    }
    wait_.wakeAll();
    if (isRunning())
        wait();
}

void KernelWorker::run() {
    hasu::Client client;
    QString activeWorkspaceDirectory;
    for (;;) {
        Job job;
        {
            QMutexLocker locker(&mutex_);
            while (queue_.isEmpty() && !stopping_.load(std::memory_order_relaxed))
                wait_.wait(&mutex_);
            if (stopping_.load(std::memory_order_relaxed))
                return;
            job = queue_.dequeue();
        }
        execute(job, client, activeWorkspaceDirectory);
        {
            QMutexLocker locker(&mutex_);
            cancelled_.remove(job.request.id);
        }
    }
}

void KernelWorker::execute(const Job &job, hasu::Client &client,
                           QString &activeWorkspaceDirectory) {
    const auto finish = [&](const Outcome &outcome) {
        emit finished(job.request.id, outcome.ok, outcome.document, outcome.error);
    };
    if (job.cancelled->load(std::memory_order_relaxed)) {
        finish({false, {}, QStringLiteral("Cancelled.")});
        return;
    }

    const auto reportProgress = [this, id = job.request.id](qint64 completed, qint64 total) {
        emit progress(id, completed, total);
    };

    switch (job.request.task) {
    case Task::Compatibility: {
        finish({true,
                QJsonDocument(QJsonObject{{QStringLiteral("abiVersion"),
                                           static_cast<int>(hasu::Client::abiVersion())},
                                          {QStringLiteral("kernelVersion"),
                                           hasu::Client::version()},
                                          {QStringLiteral("compatible"),
                                           hasu::Client::compatible()}}),
                {}});
        return;
    }
    case Task::OpenWorkspace: {
        client.close();
        activeWorkspaceDirectory.clear();
        if (!hasu::Client::compatible()) {
            finish({false, {}, QStringLiteral("This Hasu Kernel build does not support ABI 1.")});
            return;
        }
        if (job.request.workspaceDirectory.isEmpty()) {
            finish({false, {}, QStringLiteral("Choose a local workspace folder.")});
            return;
        }
        const auto directory = cleanWorkspacePath(job.request.workspaceDirectory);
        const auto database = databaseFor(directory);
        if (directory.isEmpty() || database.isEmpty() || !client.open(database)) {
            finish({false, {}, QStringLiteral("Could not open the workspace database.")});
            return;
        }
        const auto summary = client.call(QStringLiteral("workspace.summary"));
        if (!summary.ok) {
            client.close();
            finish({false, {}, summary.error});
            return;
        }
        activeWorkspaceDirectory = directory;
        finish({true, summary.document, {}});
        return;
    }
    case Task::CloseWorkspace:
        client.close();
        activeWorkspaceDirectory.clear();
        finish({true, QJsonDocument(QJsonObject{}), {}});
        return;
    default:
        break;
    }

    if (!client.isOpen()
        || activeWorkspaceDirectory != cleanWorkspacePath(job.request.workspaceDirectory)) {
        finish({false, {}, QStringLiteral("The workspace changed before this operation ran.")});
        return;
    }

    switch (job.request.task) {
    case Task::Import: {
        QFile file(job.request.filePath);
        if (!job.request.filePath.isEmpty() && QFileInfo(job.request.filePath).size() > job.request.limit) {
            finish({false, {}, QStringLiteral("Choose a question file up to 32 MiB.")});
            return;
        }
        if (job.request.filePath.isEmpty() || !file.open(QIODevice::ReadOnly)) {
            finish({false, {}, QStringLiteral("Could not open the question file.")});
            return;
        }
        const auto source = file.read(KernelWorker::ImportLimit + 1);
        if (file.error() != QFile::NoError || source.size() > KernelWorker::ImportLimit) {
            finish({false, {}, QStringLiteral("Could not read the question file as UTF-8.")});
            return;
        }
        if (source.contains('\0')) {
            finish({false, {}, QStringLiteral("Could not read the question file as UTF-8.")});
            return;
        }
        const auto call = client.callRaw("question.import", source, job.cancelled.get(), reportProgress);
        finish({call.ok, call.document, call.error});
        return;
    }
    case Task::Export: {
        const auto call = client.callRaw("question.export", QByteArrayLiteral("{}"), job.cancelled.get(), reportProgress);
        if (!call.ok) {
            finish({false, {}, call.error});
            return;
        }
        const auto questions = call.document.object().value(QStringLiteral("questions")).toArray();
        QSaveFile file(job.request.filePath);
        if (job.request.filePath.isEmpty() || !file.open(QIODevice::WriteOnly)) {
            finish({false, {}, QStringLiteral("Could not create the export file.")});
            return;
        }
        const auto bytes = QJsonDocument(QJsonObject{{QStringLiteral("questions"), questions}})
                               .toJson(QJsonDocument::Indented);
        if (file.write(bytes) != bytes.size() || !file.commit()) {
            finish({false, {}, QStringLiteral("Could not write the export file.")});
            return;
        }
        finish({true, QJsonDocument(QJsonObject{{QStringLiteral("count"), questions.size()},
                                                {QStringLiteral("bytes"), bytes.size()}}),
                {}});
        return;
    }
    case Task::Bank: {
        const auto call = client.call(QStringLiteral("question.page"), job.request.payload,
                                      job.cancelled.get(), reportProgress);
        finish({call.ok, call.document, call.error});
        return;
    }
    case Task::History: {
        const auto call = client.callRaw("attempt.history", QByteArrayLiteral("{}"), job.cancelled.get(), reportProgress);
        finish({call.ok, call.document, call.error});
        return;
    }
    case Task::Analytics: {
        const auto call = client.callRaw("learning.analytics", QByteArrayLiteral("{}"), job.cancelled.get(), reportProgress);
        finish({call.ok, call.document, call.error});
        return;
    }
    case Task::StartExam: {
        const auto call = client.call("exam.start", job.request.payload, job.cancelled.get(), reportProgress);
        finish({call.ok, call.document, call.error});
        return;
    }
    case Task::CompleteExam: {
        const auto call = client.call("exam.complete", job.request.payload, job.cancelled.get(), reportProgress);
        finish({call.ok, call.document, call.error});
        return;
    }
    case Task::Summary: {
        const auto call = client.callRaw("workspace.summary", QByteArrayLiteral("{}"), job.cancelled.get(), reportProgress);
        finish({call.ok, call.document, call.error});
        return;
    }
    case Task::Duplicates: {
        const auto call = client.callRaw("concept.exact", QByteArrayLiteral("{}"), job.cancelled.get(), reportProgress);
        finish({call.ok, call.document, call.error});
        return;
    }
    case Task::Profiles: {
        const auto call = client.callRaw("profile.list", QByteArrayLiteral("{}"),
                                         job.cancelled.get(), reportProgress);
        finish({call.ok, call.document, call.error});
        return;
    }
    case Task::SaveProfile: {
        const auto call = client.call("profile.save", job.request.payload,
                                      job.cancelled.get(), reportProgress);
        finish({call.ok, call.document, call.error});
        return;
    }
    case Task::AllocateBlueprint: {
        const auto call = client.call("blueprint.allocate", job.request.payload,
                                      job.cancelled.get(), reportProgress);
        finish({call.ok, call.document, call.error});
        return;
    }
    case Task::RecordReview: {
        const auto call = client.call("review.record", job.request.payload,
                                      job.cancelled.get(), reportProgress);
        finish({call.ok, call.document, call.error});
        return;
    }
    case Task::KernelCall: {
        if (job.request.operation.isEmpty()) {
            finish({false, {}, QStringLiteral("Kernel operation is missing.")});
            return;
        }
        const auto call = client.call(job.request.operation, job.request.payload,
                                      job.cancelled.get(), reportProgress);
        finish({call.ok, call.document, call.error});
        return;
    }
    case Task::Compatibility:
    case Task::OpenWorkspace:
    case Task::CloseWorkspace:
        break;
    }
    finish({false, {}, QStringLiteral("Unknown background task.")});
}
