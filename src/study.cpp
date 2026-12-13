#include "study.hpp"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

Study::Study(const QString &directory, QObject *parent) : QObject(parent) {
    if (!directory.isEmpty())
        openWorkspace(QUrl::fromLocalFile(directory));
    else
        error_ = tr("Choose a folder for your workspace.");
}

bool Study::openWorkspace(const QUrl &directory) {
    auto path = directory.toLocalFile();
    if (session_ || path.isEmpty() || !QDir().mkpath(path)) {
        error_ = tr("Choose a local workspace folder while no examination is running.");
        emit changed();
        return false;
    }
    if (hasu_abi_version() != 1) {
        error_ = tr("Unsupported Hasu Kernel ABI.");
        emit changed();
        return false;
    }
    hasu_workspace *candidate = nullptr;
    char *message = nullptr;
    char *summary = nullptr;
    const auto filename = QDir(path).absoluteFilePath(QStringLiteral("study.sqlite3")).toUtf8();
    auto status = hasu_open(filename.constData(), &candidate, &message);
    if (status == HASU_OK)
        status = hasu_call(candidate, "workspace.summary", "{}", nullptr, nullptr, &summary, &message);
    if (status != HASU_OK) {
        error_ = message ? QString::fromUtf8(message) : tr("Could not open workspace.");
        hasu_close(candidate);
    } else {
        auto info = QJsonDocument::fromJson(QByteArray(summary)).object();
        hasu_close(workspace_);
        workspace_ = candidate;
        directory_ = QUrl::fromLocalFile(QDir(path).absolutePath());
        count_ = info.value(QStringLiteral("questionCount")).toInt();
        result_ = info.value(QStringLiteral("lastResult")).toObject().toVariantMap();
        error_.clear();
    }
    hasu_free(summary);
    hasu_free(message);
    emit changed();
    return status == HASU_OK;
}

Study::~Study() { hasu_close(workspace_); }

QVariant Study::call(const char *operation, const QVariant &request) {
    const auto input = QJsonDocument::fromVariant(request).toJson(QJsonDocument::Compact);
    char *response = nullptr;
    char *message = nullptr;
    auto status = hasu_call(workspace_, operation, input.constData(), nullptr, nullptr, &response, &message);
    QVariant result;
    if (status)
        error_ = message ? QString::fromUtf8(message) : tr("Kernel operation failed.");
    else {
        error_.clear();
        result = QJsonDocument::fromJson(QByteArray(response)).toVariant();
    }
    hasu_free(response);
    hasu_free(message);
    return result;
}

bool Study::importFile(const QUrl &url) {
    QFile file(url.toLocalFile());
    constexpr qint64 maximumSize = 32 * 1024 * 1024;
    if (session_ || !url.isLocalFile() || !file.open(QIODevice::ReadOnly) || file.size() > maximumSize) {
        error_ = tr("Choose a local question file up to 32 MiB while no examination is running.");
        emit changed();
        return false;
    }
    auto source = file.read(maximumSize + 1);
    if (file.error() != QFile::NoError || source.size() > maximumSize || source.contains('\0')) {
        error_ = tr("Could not read the question file as UTF-8.");
        emit changed();
        return false;
    }
    char *response = nullptr;
    char *message = nullptr;
    auto status = hasu_call(workspace_, "question.import", source.constData(), nullptr, nullptr, &response, &message);
    if (status)
        error_ = message ? QString::fromUtf8(message) : tr("Import failed.");
    else {
        auto result = QJsonDocument::fromJson(QByteArray(response)).object();
        count_ += result.value(QStringLiteral("added")).toInt();
        error_.clear();
    }
    hasu_free(response);
    hasu_free(message);
    emit changed();
    return status == HASU_OK;
}

bool Study::start() {
    if (session_)
        return false;
    const auto document = call("exam.start", QVariantMap{{QStringLiteral("count"), 1}}).toMap();
    const auto questions = document.value(QStringLiteral("questions")).toList();
    if (!questions.isEmpty()) {
        session_ = document.value(QStringLiteral("session")).toLongLong();
        question_ = questions.first().toMap();
        result_.clear();
    }
    emit changed();
    return session_ != 0;
}

bool Study::complete(const QVariantList &selection) {
    if (!session_)
        return false;
    QVariantList responses;
    responses.append(QVariantMap{{QStringLiteral("selection"), selection}});
    auto completed = call("exam.complete", QVariantMap{
        {QStringLiteral("session"), session_}, {QStringLiteral("responses"), responses}});
    if (!completed.isValid()) {
        emit changed();
        return false;
    }
    auto stored = call("exam.result", QVariantMap{{QStringLiteral("session"), session_}}).toMap();
    result_ = stored.value(QStringLiteral("result")).toMap();
    if (result_.isEmpty())
        result_ = completed.toMap();
    session_ = 0;
    question_.clear();
    emit changed();
    return true;
}
