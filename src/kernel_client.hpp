#pragma once

#include <QByteArray>
#include <QJsonDocument>
#include <QString>
#include <atomic>
#include <functional>

struct hasu_workspace;

namespace hasu {

// Result of one call across the Kernel C ABI. The document is empty when the
// call failed; error always carries a human readable reason in that case.
struct CallResult {
    bool ok = false;
    int status = 0;
    QJsonDocument document;
    QString error;
};

// A single owning handle to a Hasu Kernel workspace. Desktop confines its only
// instance to KernelWorker's thread, including construction, use and close.
class Client {
public:
    Client() = default;
    ~Client();
    Client(const Client &) = delete;
    Client &operator=(const Client &) = delete;
    Client(Client &&other) noexcept;
    Client &operator=(Client &&other) noexcept;

    bool open(const QString &databasePath);
    void close();
    bool isOpen() const { return workspace_ != nullptr; }

    CallResult callRaw(const QByteArray &operation, const QByteArray &request,
                       const std::atomic_bool *cancel = nullptr,
                       const std::function<void(qint64, qint64)> &progress = {}) const;
    CallResult call(const QString &operation, const QJsonDocument &request = {},
                    const std::atomic_bool *cancel = nullptr,
                    const std::function<void(qint64, qint64)> &progress = {}) const;

    static quint32 abiVersion();
    static QString version();
    static bool compatible();

private:
    hasu_workspace *workspace_ = nullptr;
};

// Convenience used by Desktop and its worker: a directory owns one SQLite
// database named study.sqlite3.
QString databasePath(const QString &workspaceDirectory);

} // namespace hasu
