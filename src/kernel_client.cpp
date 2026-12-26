#include "kernel_client.hpp"

#include <QDir>
#include <QJsonObject>
#include <hasu_kernel.h>

namespace hasu {
namespace {

struct ProgressState {
    const std::atomic_bool *cancel = nullptr;
    const std::function<void(qint64, qint64)> *callback = nullptr;
};

int32_t progressHook(void *context, uint64_t completed, uint64_t total) {
    auto *state = static_cast<ProgressState *>(context);
    if (state->cancel && state->cancel->load(std::memory_order_relaxed))
        return 1;
    if (state->callback && *state->callback)
        (*state->callback)(static_cast<qint64>(completed), static_cast<qint64>(total));
    return 0;
}

} // namespace

Client::~Client() { close(); }

Client::Client(Client &&other) noexcept : workspace_(other.workspace_) {
    other.workspace_ = nullptr;
}

Client &Client::operator=(Client &&other) noexcept {
    if (this != &other) {
        close();
        workspace_ = other.workspace_;
        other.workspace_ = nullptr;
    }
    return *this;
}

bool Client::open(const QString &databasePath) {
    close();
    if (databasePath.isEmpty())
        return false;
    const auto encoded = databasePath.toUtf8();
    hasu_workspace *candidate = nullptr;
    char *message = nullptr;
    const auto status = hasu_open(encoded.constData(), &candidate, &message);
    hasu_free(message);
    if (status != HASU_OK) {
        hasu_close(candidate);
        return false;
    }
    workspace_ = candidate;
    return true;
}

void Client::close() {
    hasu_close(workspace_);
    workspace_ = nullptr;
}

CallResult Client::callRaw(const QByteArray &operation, const QByteArray &request,
                           const std::atomic_bool *cancel,
                           const std::function<void(qint64, qint64)> &progress) const {
    CallResult result;
    if (!workspace_) {
        result.status = HASU_INVALID;
        result.error = QStringLiteral("No workspace is open.");
        return result;
    }
    char *response = nullptr;
    char *message = nullptr;
    ProgressState state{cancel, &progress};
    const bool wantsProgress = progress != nullptr;
    const auto status = hasu_call(workspace_, operation.constData(), request.constData(),
                                  wantsProgress ? &progressHook : nullptr,
                                  wantsProgress ? &state : nullptr, &response, &message);
    result.status = status;
    if (status == HASU_OK) {
        result.ok = true;
        if (response)
            result.document = QJsonDocument::fromJson(QByteArray(response));
    } else if (status == HASU_CANCELLED) {
        result.error = QStringLiteral("Cancelled.");
    } else {
        result.error = message ? QString::fromUtf8(message) : QStringLiteral("Kernel operation failed.");
    }
    hasu_free(response);
    hasu_free(message);
    return result;
}

CallResult Client::call(const QString &operation, const QJsonDocument &request,
                        const std::atomic_bool *cancel,
                        const std::function<void(qint64, qint64)> &progress) const {
    const auto payload = request.isNull() ? QByteArrayLiteral("{}")
                                         : request.toJson(QJsonDocument::Compact);
    return callRaw(operation.toUtf8(), payload, cancel, progress);
}

quint32 Client::abiVersion() { return hasu_abi_version(); }

QString Client::version() { return QString::fromUtf8(hasu_version()); }

bool Client::compatible() { return hasu_abi_version() == 1; }

QString databasePath(const QString &workspaceDirectory) {
    if (workspaceDirectory.isEmpty())
        return {};
    return QDir(workspaceDirectory).absoluteFilePath(QStringLiteral("study.sqlite3"));
}

} // namespace hasu
