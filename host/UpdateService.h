#pragma once

#include "QNetworkHttpGet.h"

#include <QDateTime>
#include <QObject>
#include <QString>
#include <QUrl>

enum class UpdatePlatform
{
    AndroidArm64,
    WindowsX64,
    Unsupported
};

struct UpdateArtifact
{
    QUrl url;
    QString sha256;
    qint64 size{0};

    bool isValid() const { return url.isValid() && !url.isEmpty(); }
};

struct UpdateInfo
{
    QString version;
    int versionCode{0};
    QString releasedAt;
    QString notes;
    UpdateArtifact androidArtifact;
    UpdateArtifact windowsArtifact;

    bool hasAnyPlatformArtifact() const
    {
        return androidArtifact.isValid() || windowsArtifact.isValid();
    }

    UpdateArtifact artifactForPlatform(UpdatePlatform platform) const
    {
        switch (platform) {
        case UpdatePlatform::AndroidArm64:
            return androidArtifact;
        case UpdatePlatform::WindowsX64:
            return windowsArtifact;
        case UpdatePlatform::Unsupported:
            break;
        }
        return {};
    }
};

class UpdateService : public QObject
{
    Q_OBJECT

public:
    explicit UpdateService(QObject *parent = nullptr);
    static UpdateService *instance();

    QString currentVersion() const { return m_currentVersion; }
    int currentVersionCode() const { return m_currentVersionCode; }

    QString updateBaseUrl() const { return m_baseUrl; }
    void setUpdateBaseUrl(const QString &url) { m_baseUrl = url; }

    void checkForUpdate();
    void downloadUpdate(const UpdateArtifact &artifact, const QString &targetPath);
    void cancelDownload();

    static UpdatePlatform currentPlatform();
    static bool isNewerVersion(const QString &remoteVer, const QString &currentVer);
    static bool isNewerVersionCode(int remoteCode, int currentCode);
    static int versionCodeFrom(const QString &version);
    static bool isUpdateAvailable(const UpdateInfo &remote,
                                  const QString &installedVersion,
                                  int installedCode);
    static bool isUpdateAvailableForPlatform(const UpdateInfo &remote,
                                             const QString &installedVersion,
                                             int installedCode,
                                             UpdatePlatform platform);

signals:
    void updateChecked(bool updateAvailable, const UpdateInfo &info);
    void checkFailed(const QString &error);
    void downloadProgress(qint64 received, qint64 total);
    void downloadFinished(const QString &filePath);
    void downloadFailed(const QString &error);

private:
    void adoptInstalledIdentity();

    QString m_baseUrl{QStringLiteral("https://pb.rock-my-retirement.com/updates-tripplanner")};
    QString m_currentVersion;
    int m_currentVersionCode{0};
    QNetworkHttpGet m_http;
};
