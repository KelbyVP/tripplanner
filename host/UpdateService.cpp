#include "UpdateService.h"

#include "AppVersion.h"
#include "UpdateDownloader.h"
#include "UpdateFeed.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QUrl>
#include <QUrlQuery>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#endif

UpdateService *UpdateService::instance()
{
    static UpdateService *s_instance = nullptr;
    if (!s_instance) {
        s_instance = new UpdateService();
    }
    return s_instance;
}

UpdateService::UpdateService(QObject *parent)
    : QObject(parent)
{
    adoptInstalledIdentity();
}

void UpdateService::adoptInstalledIdentity()
{
    QString ver = QCoreApplication::applicationVersion().trimmed();
#ifdef TP_APP_VERSION
    if (ver.isEmpty())
        ver = QString::fromUtf8(TP_APP_VERSION);
#endif
    m_currentVersion = ver;
    m_currentVersionCode = versionCodeFrom(ver);
}

bool UpdateService::isNewerVersionCode(int remoteCode, int currentCode)
{
    return AppVersion::isNewerVersionCode(remoteCode, currentCode);
}

bool UpdateService::isNewerVersion(const QString &remoteVer, const QString &currentVer)
{
    return AppVersion::isNewerVersion(remoteVer, currentVer);
}

int UpdateService::versionCodeFrom(const QString &version)
{
    return AppVersion::versionCodeFrom(version);
}

UpdatePlatform UpdateService::currentPlatform()
{
#if defined(Q_OS_ANDROID)
    return UpdatePlatform::AndroidArm64;
#elif defined(Q_OS_WIN)
    return UpdatePlatform::WindowsX64;
#else
    return UpdatePlatform::Unsupported;
#endif
}

bool UpdateService::isUpdateAvailable(const UpdateInfo &remote,
                                      const QString &installedVersion,
                                      int installedCode)
{
    const QString remoteVer = remote.version.trimmed();
    const QString currentVer = installedVersion.trimmed();
    if (!remoteVer.isEmpty() && !currentVer.isEmpty())
        return isNewerVersion(remoteVer, currentVer);
    if (remote.versionCode > 0 && installedCode > 0)
        return isNewerVersionCode(remote.versionCode, installedCode);
    return false;
}

bool UpdateService::isUpdateAvailableForPlatform(const UpdateInfo &remote,
                                                 const QString &installedVersion,
                                                 int installedCode,
                                                 UpdatePlatform platform)
{
    if (!isUpdateAvailable(remote, installedVersion, installedCode))
        return false;
    if (!remote.hasAnyPlatformArtifact())
        return true;
    if (platform == UpdatePlatform::Unsupported)
        return false;
    return remote.artifactForPlatform(platform).isValid();
}

void UpdateService::checkForUpdate()
{
    adoptInstalledIdentity();
#ifdef Q_OS_ANDROID
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (context.isValid()) {
        QJniObject pm = context.callObjectMethod("getPackageManager", "()Landroid/content/pm/PackageManager;");
        QJniObject pkgName = context.callObjectMethod("getPackageName", "()Ljava/lang/String;");
        if (pm.isValid() && pkgName.isValid()) {
            QJniObject pkgInfo = pm.callObjectMethod(
                "getPackageInfo",
                "(Ljava/lang/String;I)Landroid/content/pm/PackageInfo;",
                pkgName.object<jstring>(),
                jint(0));
            if (pkgInfo.isValid()) {
                QJniObject versionName = pkgInfo.getObjectField("versionName", "Ljava/lang/String;");
                if (versionName.isValid()) {
                    const QString name = versionName.toString().trimmed();
                    if (!name.isEmpty())
                        m_currentVersion = name;
                }
                if (!m_currentVersion.isEmpty()) {
                    m_currentVersionCode = versionCodeFrom(m_currentVersion);
                } else {
                    jlong verCode = pkgInfo.callMethod<jlong>("getLongVersionCode");
                    if (verCode > 0)
                        m_currentVersionCode = static_cast<int>(verCode);
                }
            }
        }
    }
#endif

    QUrl url(m_baseUrl);
    QString path = url.path();
    if (path.endsWith(QLatin1Char('/')))
        path.chop(1);
    url.setPath(path + QStringLiteral("/latest.json"));
    QUrlQuery query(url);
    query.addQueryItem(QStringLiteral("t"),
                       QString::number(QDateTime::currentSecsSinceEpoch()));
    url.setQuery(query);

    qInfo() << "[UpdateService] Checking for updates at:" << url.toString() << "currentVersionCode:" << m_currentVersionCode;

    m_http.get(url, [this](const QByteArray &body, const QString &error) {
        if (!error.isEmpty()) {
            qWarning() << "[UpdateService] Check failed:" << error;
            emit checkFailed(error);
            return;
        }

        UpdateInfo info;
        QString parseError;
        if (!UpdateFeed::fromManifest(body, &info, &parseError)) {
            qWarning() << "[UpdateService]" << parseError;
            emit checkFailed(parseError.isEmpty() ? QStringLiteral("Invalid JSON in manifest") : parseError);
            return;
        }

        const UpdatePlatform platform = currentPlatform();
        const bool available = (platform == UpdatePlatform::Unsupported)
            ? isUpdateAvailable(info, m_currentVersion, m_currentVersionCode)
            : isUpdateAvailableForPlatform(info, m_currentVersion, m_currentVersionCode, platform);

        qInfo() << "[UpdateService] Update checked. Available:" << available
                << "remote:" << info.version << "installed:" << m_currentVersion
                << "remoteCode:" << info.versionCode << "currentCode:" << m_currentVersionCode;
        emit updateChecked(available, info);
    });
}

void UpdateService::downloadUpdate(const UpdateArtifact &artifact, const QString &targetPath)
{
    UpdateDownloader::save(
        m_http, artifact, targetPath,
        [this](qint64 received, qint64 total) { emit downloadProgress(received, total); },
        [this](const QString &path, const QString &error) {
            if (!error.isEmpty())
                emit downloadFailed(error);
            else
                emit downloadFinished(path);
        });
}

void UpdateService::cancelDownload()
{
    m_http.cancelDownload();
}
