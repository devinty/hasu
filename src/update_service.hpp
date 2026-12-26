#ifndef UPDATE_SERVICE_HPP
#define UPDATE_SERVICE_HPP

#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QJsonArray>
#include <QDateTime>
#include <QString>
#include <QSslError>

class UpdateService : public QObject {
    Q_OBJECT
public:
    enum class State : int {
        Unsupported = 0,
        Disabled,
        Idle,
        Checking,
        UpToDate,
        UpdateAvailable,
        Downloading,
        Verifying,
        CompatibilityCheck,
        ReadyToInstall,
        Installing,
        RestartRequired,
        Recovering,
        RolledBack,
        Cancelled,
        Failed,
        Offline,
        RateLimited
    };
    Q_ENUM(State)

    enum class Channel : int {
        Stable = 0,
        Git
    };
    Q_ENUM(Channel)

    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(Channel channel READ channel WRITE setChannel NOTIFY channelChanged)
    Q_PROPERTY(QString currentShortSha READ currentShortSha NOTIFY currentShortShaChanged)
    Q_PROPERTY(bool updateAvailable READ updateAvailable NOTIFY updateAvailableChanged)
    Q_PROPERTY(QString availableVersion READ availableVersion NOTIFY availableMetadataChanged)
    Q_PROPERTY(QString availableShortSha READ availableShortSha NOTIFY availableMetadataChanged)
    Q_PROPERTY(QString availableBuildTimestamp READ availableBuildTimestamp NOTIFY availableMetadataChanged)
    Q_PROPERTY(QString availableReleaseNotes READ availableReleaseNotes NOTIFY availableMetadataChanged)

    explicit UpdateService(QObject *parent = nullptr);
    ~UpdateService();

    // State accessors
    State state() const;
    Channel channel() const;
    QString currentVersion() const;
    QString currentCommitSha() const;
    QString currentShortSha() const;
    QString currentBuildTimestamp() const;
    QString currentBuildId() const;
    QString currentOs() const;
    QString currentArch() const;
    QString currentQtVersion() const;
    QString currentKernelVersion() const;
    QString currentKernelAbiVersion() const;
    QString currentMotionRevision() const;
    qint64 currentDiskUsage() const;

    bool updateAvailable() const { return m_updateAvailable; }
    QString availableVersion() const { return m_availableVersion; }
    QString availableShortSha() const { return m_availableShortSha; }
    QString availableBuildTimestamp() const { return m_availableBuildTimestamp; }
    QString availableReleaseNotes() const { return m_availableReleaseNotes; }

    // Mutators
    void setChannel(Channel channel);
    void setCurrentVersion(const QString &version);
    void setCurrentCommitSha(const QString &sha);
    void setCurrentShortSha(const QString &sha);
    void setCurrentBuildTimestamp(const QString &timestamp);
    void setCurrentBuildId(const QString &id);
    void setCurrentOs(const QString &os);
    void setCurrentArch(const QString &arch);
    void setCurrentQtVersion(const QString &version);
    void setCurrentKernelVersion(const QString &version);
    void setCurrentKernelAbiVersion(const QString &version);
    void setCurrentMotionRevision(const QString &revision);
    void setCurrentDiskUsage(qint64 usage);

    // Public API
    void checkForUpdates();
    bool downloadUpdate();
    void installUpdate();
    void cancelUpdate();

    static QString stateToString(State state);
    static Channel channelFromString(const QString &str);
    static QString channelToString(Channel channel);
    static bool isStableChannel(Channel channel);
    static bool isGitChannel(Channel channel);

signals:
    void stateChanged(State newState);
    void channelChanged(Channel newChannel);
    void currentVersionChanged(const QString &version);
    void currentCommitShaChanged(const QString &sha);
    void currentShortShaChanged(const QString &sha);
    void currentBuildTimestampChanged(const QString &timestamp);
    void currentBuildIdChanged(const QString &id);
    void currentOsChanged(const QString &os);
    void currentArchChanged(const QString &arch);
    void currentQtVersionChanged(const QString &version);
    void currentKernelVersionChanged(const QString &version);
    void currentKernelAbiVersionChanged(const QString &version);
    void currentMotionRevisionChanged(const QString &revision);
    void currentDiskUsageChanged(qint64 usage);
    void updateAvailableChanged(bool available);
    void availableMetadataChanged();
    void downloadProgress(qint64 bytesReceived, qint64 bytesTotal);
    void compatibilityCheckStarted();
    void installationCompleted();
    void errorOccurred(const QString &message);

private:
    State m_currentState;
    Channel m_currentChannel;
    QString m_currentVersion;
    QString m_currentCommitSha;
    QString m_currentShortSha;
    QString m_currentBuildTimestamp;
    QString m_currentBuildId;
    QString m_currentOs;
    QString m_currentArch;
    QString m_currentQtVersion;
    QString m_currentKernelVersion;
    QString m_currentKernelAbiVersion;
    QString m_currentMotionRevision;
    qint64 m_currentDiskUsage;
    QNetworkAccessManager *m_manager;

    bool m_updateAvailable;
    QString m_availableVersion;
    QString m_availableCommitSha;
    QString m_availableShortSha;
    QString m_availableBuildTimestamp;
    QString m_availableBuildId;
    QString m_availableReleaseNotes;
    QString m_assetsUrl;
    QJsonArray m_availableAssets;

    QNetworkReply *m_downloadReply;
    qint64 m_downloadTotalSize;
    qint64 m_downloadReceived;

    void handleUpdateReply(QNetworkReply *reply);
    void handleStableRelease(const QJsonDocument &doc);
    void handleGitRelease(const QJsonDocument &doc);
    void handleDownloadFinished();
    bool verifyCompatibility(const QByteArray &artifactData);
};

#endif // UPDATE_SERVICE_HPP