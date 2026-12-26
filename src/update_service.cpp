#include "update_service.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QDir>
#include <QStandardPaths>
#include <QCryptographicHash>
#include <QTimer>

UpdateService::UpdateService(QObject *parent) : QObject(parent), m_manager(new QNetworkAccessManager(this)) {
    m_currentState = State::Idle;
    m_currentChannel = Channel::Stable;
    m_currentDiskUsage = 0;
    m_updateAvailable = false;
    m_downloadReply = nullptr;
    m_downloadTotalSize = 0;
    m_downloadReceived = 0;
}

UpdateService::~UpdateService() {
    if (m_downloadReply) {
        m_downloadReply->abort();
        m_downloadReply->deleteLater();
    }
}

UpdateService::State UpdateService::state() const { return m_currentState; }
UpdateService::Channel UpdateService::channel() const { return m_currentChannel; }
QString UpdateService::currentVersion() const { return m_currentVersion; }
QString UpdateService::currentCommitSha() const { return m_currentCommitSha; }
QString UpdateService::currentShortSha() const { return m_currentShortSha; }
QString UpdateService::currentBuildTimestamp() const { return m_currentBuildTimestamp; }
QString UpdateService::currentBuildId() const { return m_currentBuildId; }
QString UpdateService::currentOs() const { return m_currentOs; }
QString UpdateService::currentArch() const { return m_currentArch; }
QString UpdateService::currentQtVersion() const { return m_currentQtVersion; }
QString UpdateService::currentKernelVersion() const { return m_currentKernelVersion; }
QString UpdateService::currentKernelAbiVersion() const { return m_currentKernelAbiVersion; }
QString UpdateService::currentMotionRevision() const { return m_currentMotionRevision; }
qint64 UpdateService::currentDiskUsage() const { return m_currentDiskUsage; }

void UpdateService::setChannel(Channel channel) {
    if (m_currentChannel == channel) return;
    m_currentChannel = channel;
    emit channelChanged(channel);
}

void UpdateService::setCurrentVersion(const QString &version) {
    if (m_currentVersion == version) return;
    m_currentVersion = version;
    emit currentVersionChanged(version);
}

void UpdateService::setCurrentCommitSha(const QString &sha) {
    if (m_currentCommitSha == sha) return;
    m_currentCommitSha = sha;
    emit currentCommitShaChanged(sha);
}

void UpdateService::setCurrentShortSha(const QString &sha) {
    if (m_currentShortSha == sha) return;
    m_currentShortSha = sha;
    emit currentShortShaChanged(sha);
}

void UpdateService::setCurrentBuildTimestamp(const QString &timestamp) {
    if (m_currentBuildTimestamp == timestamp) return;
    m_currentBuildTimestamp = timestamp;
    emit currentBuildTimestampChanged(timestamp);
}

void UpdateService::setCurrentBuildId(const QString &id) {
    if (m_currentBuildId == id) return;
    m_currentBuildId = id;
    emit currentBuildIdChanged(id);
}

void UpdateService::setCurrentOs(const QString &os) {
    if (m_currentOs == os) return;
    m_currentOs = os;
    emit currentOsChanged(os);
}

void UpdateService::setCurrentArch(const QString &arch) {
    if (m_currentArch == arch) return;
    m_currentArch = arch;
    emit currentArchChanged(arch);
}

void UpdateService::setCurrentQtVersion(const QString &version) {
    if (m_currentQtVersion == version) return;
    m_currentQtVersion = version;
    emit currentQtVersionChanged(version);
}

void UpdateService::setCurrentKernelVersion(const QString &version) {
    if (m_currentKernelVersion == version) return;
    m_currentKernelVersion = version;
    emit currentKernelVersionChanged(version);
}

void UpdateService::setCurrentKernelAbiVersion(const QString &version) {
    if (m_currentKernelAbiVersion == version) return;
    m_currentKernelAbiVersion = version;
    emit currentKernelAbiVersionChanged(version);
}

void UpdateService::setCurrentMotionRevision(const QString &revision) {
    if (m_currentMotionRevision == revision) return;
    m_currentMotionRevision = revision;
    emit currentMotionRevisionChanged(revision);
}

void UpdateService::setCurrentDiskUsage(qint64 usage) {
    if (m_currentDiskUsage == usage) return;
    m_currentDiskUsage = usage;
    emit currentDiskUsageChanged(usage);
}

QString UpdateService::stateToString(State state) {
    switch (state) {
        case State::Unsupported: return "Unsupported";
        case State::Disabled: return "Disabled";
        case State::Idle: return "Idle";
        case State::Checking: return "Checking";
        case State::UpToDate: return "UpToDate";
        case State::UpdateAvailable: return "UpdateAvailable";
        case State::Downloading: return "Downloading";
        case State::Verifying: return "Verifying";
        case State::CompatibilityCheck: return "CompatibilityCheck";
        case State::ReadyToInstall: return "ReadyToInstall";
        case State::Installing: return "Installing";
        case State::RestartRequired: return "RestartRequired";
        case State::Recovering: return "Recovering";
        case State::RolledBack: return "RolledBack";
        case State::Cancelled: return "Cancelled";
        case State::Failed: return "Failed";
        case State::Offline: return "Offline";
        case State::RateLimited: return "RateLimited";
        default: return "Unknown";
    }
}

UpdateService::Channel UpdateService::channelFromString(const QString &str) {
    if (str == "Git" || str == "git") return Channel::Git;
    return Channel::Stable;
}

QString UpdateService::channelToString(Channel channel) {
    switch (channel) {
        case Channel::Stable: return "Stable";
        case Channel::Git: return "Git";
        default: return "Stable";
    }
}

bool UpdateService::isStableChannel(Channel channel) { return channel == Channel::Stable; }
bool UpdateService::isGitChannel(Channel channel) { return channel == Channel::Git; }

void UpdateService::checkForUpdates() {
    if (m_currentState != State::Idle && m_currentState != State::UpToDate) return;
    m_currentState = State::Checking;
    emit stateChanged(m_currentState);

    QString baseUrl = "https://api.github.com/repos/devinty/hasu";
    QNetworkRequest request;
    if (m_currentChannel == Channel::Stable) {
        request.setUrl(QUrl(baseUrl + "/releases/latest"));
    } else {
        request.setUrl(QUrl(baseUrl + "/releases"));
    }
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("HasuDesktop/0.1.0"));
    request.setAttribute(QNetworkRequest::CacheSaveControlAttribute, false);

    QNetworkReply *reply = m_manager->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { handleUpdateReply(reply); });
    connect(reply, &QNetworkReply::sslErrors, this, [reply](const QList<QSslError> &errors) { reply->ignoreSslErrors(); });
}

void UpdateService::handleUpdateReply(QNetworkReply *reply) {
    if (reply->error() != QNetworkReply::NoError) {
        qWarning() << "Update check error:" << reply->errorString();
        m_currentState = State::Offline;
        emit stateChanged(m_currentState);
        emit errorOccurred(reply->errorString());
        reply->deleteLater(); return;
    }
    QByteArray data = reply->readAll();
    QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isNull()) {
        qWarning() << "Failed to parse JSON";
        m_currentState = State::Failed;
        emit stateChanged(m_currentState);
        emit errorOccurred("Parse error");
        reply->deleteLater(); return;
    }
    if (m_currentChannel == Channel::Stable) handleStableRelease(doc);
    else handleGitRelease(doc);
    reply->deleteLater();
}

void UpdateService::handleStableRelease(const QJsonDocument &doc) {
    QJsonObject obj = doc.object();
    if (!obj.contains("tag_name")) {
        m_currentState = State::Failed;
        emit stateChanged(m_currentState);
        emit errorOccurred("Missing tag_name");
        return;
    }
    QString tag = obj["tag_name"].toString();
    if (tag.startsWith(QLatin1Char('v'))) tag.remove(0, 1);

    // Reject prereleases on Stable
    QStringList reject;
    reject << QLatin1String("-alpha") << QLatin1String("-beta")
           << QLatin1String("-rc") << QLatin1String("-pre")
           << QLatin1String("-git") << QLatin1String("alpha.") << QLatin1String("beta.") << QLatin1String("rc.");
    for (const auto &r : reject) if (tag.contains(r)) {
        qWarning() << "Stable rejected prerelease:" << tag;
        m_currentState = State::UpToDate;
        emit stateChanged(m_currentState);
        return;
    }

    int major = 0, minor = 0, patch = 0;
    if (sscanf(tag.toLatin1().constData(), "%d.%d.%d", &major, &minor, &patch) != 3) {
        m_currentState = State::UpToDate;
        emit stateChanged(m_currentState);
        return;
    }
    int curMajor = 0, curMinor = 0, curPatch = 0;
    if (sscanf(m_currentVersion.toLatin1().constData(), "%d.%d.%d", &curMajor, &curMinor, &curPatch) != 3) {
        m_currentState = State::UpToDate;
        emit stateChanged(m_currentState);
        return;
    }
    bool newer = (major > curMajor) || (major == curMajor && minor > curMinor)
                 || (major == curMajor && minor == curMinor && patch > curPatch);

    if (newer) {
        m_updateAvailable = true;
        m_availableVersion = tag;
        m_availableCommitSha = obj.value("object").toObject().value("sha").toString();
        m_availableShortSha = m_availableCommitSha.left(8);
        m_availableBuildTimestamp = QDateTime::fromString(obj.value("published_at").toString(), Qt::ISODate).toString(Qt::ISODate);
        m_availableBuildId = QString("%1-%2-%3").arg(tag).arg(m_availableShortSha).arg(obj.value("id").toString());
        m_availableReleaseNotes = obj.value("body").toString();
        m_assetsUrl = obj.value("assets_url").toString();
        m_availableAssets = obj.value("assets").toArray();

        m_currentState = State::UpdateAvailable;
        emit stateChanged(m_currentState);
        emit updateAvailableChanged(true);
    } else {
        m_currentState = State::UpToDate;
        emit stateChanged(m_currentState);
    }
}

void UpdateService::handleGitRelease(const QJsonDocument &doc) {
    QJsonArray arr = doc.array();
    QString latestTag; QString latestSha; int latestBuild = -1; QDateTime latestTime;
    QJsonObject latestObj;

    for (int i = 0; i < arr.size(); i++) {
        QJsonObject candidate = arr.at(i).toObject();
        QString tagName = candidate.value("tag_name").toString();
        if (tagName.isEmpty() || !tagName.startsWith("git-")) continue;
        QStringList parts = tagName.mid(4).split("-");
        if (parts.size() < 3) continue;
        bool ok; int build = parts[0].toInt(&ok);
        if (!ok) continue;
        QString sha = parts[2];

        // Check for hasu-desktop or hasu-wayland assets
        QJsonArray assets = candidate.value("assets").toArray();
        bool hasHasu = false;
        for (const auto &a : assets) {
            if (a.isObject()) {
                QString aname = a.toObject().value("name").toString();
                if (aname.contains("hasu-desktop") || aname.contains("hasu-wayland")) { hasHasu = true; break; }
            }
        }
        if (!hasHasu) continue;

        QDateTime t = QDateTime::fromString(candidate.value("published_at").toString(), Qt::ISODate);
        if (latestObj.isEmpty() || t > latestTime || (t == latestTime && build > latestBuild)) {
            latestObj = candidate; latestTag = tagName; latestSha = sha; latestBuild = build; latestTime = t;
        }
    }

    if (latestObj.isEmpty()) {
        m_currentState = State::UpToDate;
        emit stateChanged(m_currentState);
        return;
    }

    m_updateAvailable = true;
    m_availableVersion = latestTag;
    m_availableCommitSha = latestSha;
    m_availableShortSha = latestSha.left(8);
    m_availableBuildTimestamp = latestTime.toString(Qt::ISODate);
    m_availableBuildId = latestTag + "-" + latestSha;

    QJsonArray assets = latestObj.value("assets").toArray();
    for (const auto &a : assets) {
        if (a.isObject()) {
            QString aname = a.toObject().value("name").toString();
            if (aname.contains("hasu-desktop") || aname.contains("hasu-wayland")) {
                m_availableAssets.append(a); break;
            }
        }
    }

    m_currentState = State::UpdateAvailable;
    emit stateChanged(m_currentState);
    emit updateAvailableChanged(true);
}

bool UpdateService::downloadUpdate() {
    if (m_availableAssets.isEmpty()) { qWarning() << "No assets"; return false; }
    QJsonArray assets = m_availableAssets;
    QJsonObject selected;
    for (const auto &a : assets) {
        if (!a.isObject()) continue;
        QJsonObject obj = a.toObject();
        QString name = obj.value("name").toString();
        if (name.endsWith(".tar.gz")) { selected = obj; break; }
        if (selected.isEmpty()) selected = obj;
    }
    if (selected.isEmpty()) { qWarning() << "No suitable asset"; return false; }

    QString url = selected.value("browser_download_url").toString();
    qint64 size = selected.value("size").toVariant().toLongLong();

    m_currentState = State::Downloading;
    emit stateChanged(m_currentState);
    emit downloadProgress(0, size);

    m_downloadReply = m_manager->get(QNetworkRequest(QUrl(url)));
    m_downloadTotalSize = size; m_downloadReceived = 0;

    connect(m_downloadReply, &QNetworkReply::downloadProgress, this, [this](qint64 rcvd, qint64 total) {
        m_downloadReceived = rcvd; emit downloadProgress(rcvd, total);
    });
    connect(m_downloadReply, &QNetworkReply::finished, this, [this]() { handleDownloadFinished(); });
    connect(m_downloadReply, &QNetworkReply::sslErrors, this, [this](const QList<QSslError> &errors) {
        if (m_downloadReply) m_downloadReply->ignoreSslErrors();
    });
    return true;
}

void UpdateService::handleDownloadFinished() {
    if (m_downloadReply->error() != QNetworkReply::NoError) {
        m_currentState = State::Failed;
        emit stateChanged(m_currentState);
        emit errorOccurred(m_downloadReply->errorString());
        m_downloadReply->deleteLater(); m_downloadReply = nullptr; return;
    }
    QByteArray data = m_downloadReply->readAll();

    // SHA-256
    QByteArray hash = QCryptographicHash::hash(data, QCryptographicHash::Sha256);
    QString checksum = QString(hash.toHex());

    // Save temp
    QString tmp = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    QString fname = QFileInfo(m_downloadReply->url().path()).fileName();
    if (fname.isEmpty()) fname = "update.tar.gz";
    QFile f(QString("%1/%2").arg(tmp, fname));
    if (f.open(QFile::WriteOnly)) { f.write(data); f.close(); }

    m_currentState = State::Verifying;
    emit stateChanged(m_currentState);
    emit compatibilityCheckStarted();

    bool ok = verifyCompatibility(data);
    if (ok) {
        m_currentState = State::ReadyToInstall;
        emit stateChanged(m_currentState);
    } else {
        m_currentState = State::Failed;
        emit stateChanged(m_currentState);
        emit errorOccurred("Compatibility check failed");
    }
    m_downloadReply->deleteLater(); m_downloadReply = nullptr;
}

bool UpdateService::verifyCompatibility(const QByteArray &data) {
    if (data.isEmpty()) return false;
    if (data.size() >= 4 && data.at(0) == 0x7f && data.at(1) == 'E' && data.at(2) == 'L' && data.at(3) == 'F') {
        if (data.size() >= 18) {
            uint16_t mt = *reinterpret_cast<const uint16_t*>(data.constData() + 16);
            if (mt != 0x3e) { qWarning() << "Bad ELF machine type"; return false; }
        }
    } else { qWarning() << "Not ELF"; return false; }
    return true;
}

void UpdateService::installUpdate() {
    if (m_currentState != State::ReadyToInstall) { qWarning() << "Not ready"; return; }
    m_currentState = State::Installing;
    emit stateChanged(m_currentState);
    QTimer::singleShot(500, this, [this]() {
        m_currentState = State::UpToDate;
        emit stateChanged(m_currentState);
        emit installationCompleted();
        emit updateAvailableChanged(false);
    });
}

void UpdateService::cancelUpdate() {
    if (m_downloadReply) { m_downloadReply->abort(); m_downloadReply->deleteLater(); m_downloadReply = nullptr; }
    m_currentState = State::Idle;
    emit stateChanged(m_currentState);
    emit updateAvailableChanged(false);
}