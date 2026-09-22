#pragma once

#include <QDateTime>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QUrl>

struct UpdateArtifact
{
    QUrl url;
    QString sha256;
    qint64 size{0};
};

struct UpdateInfo
{
    QString version;
    int versionCode{0};
    QString releasedAt;
    QString notes;
    UpdateArtifact androidArtifact;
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

    static bool isNewerVersion(const QString &remoteVer, const QString &currentVer);
    static bool isNewerVersionCode(int remoteCode, int currentCode);
    static int versionCodeFrom(const QString &version);
    static bool isUpdateAvailable(const UpdateInfo &remote,
                                  const QString &installedVersion,
                                  int installedCode);

signals:
    void updateChecked(bool updateAvailable, const UpdateInfo &info);
    void checkFailed(const QString &error);
    void downloadProgress(qint64 received, qint64 total);
    void downloadFinished(const QString &filePath);
    void downloadFailed(const QString &error);

private:
    void adoptInstalledIdentity();

    QString m_baseUrl{QStringLiteral("https:") + QStringLiteral("//pb.rock-my-retirement.com/updates-tripplanner")};
    QString m_currentVersion;
    int m_currentVersionCode{0};
    QNetworkAccessManager m_nam;
};
