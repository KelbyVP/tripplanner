#include "UpdateService.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#endif

namespace {

QVector<int> parseVersionSegments(const QString &ver)
{
    QVector<int> segs;
    const QStringList parts = ver.split(QLatin1Char('.'));
    for (const QString &part : parts) {
        bool ok = false;
        int val = part.toInt(&ok);
        if (ok)
            segs.append(val);
    }
    return segs;
}

} // namespace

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
    return remoteCode > currentCode;
}

bool UpdateService::isNewerVersion(const QString &remoteVer, const QString &currentVer)
{
    const QVector<int> r = parseVersionSegments(remoteVer);
    const QVector<int> c = parseVersionSegments(currentVer);

    const int count = qMax(r.size(), c.size());
    for (int i = 0; i < count; ++i) {
        int rVal = (i < r.size()) ? r.at(i) : 0;
        int cVal = (i < c.size()) ? c.at(i) : 0;
        if (rVal > cVal)
            return true;
        if (rVal < cVal)
            return false;
    }
    return false;
}

int UpdateService::versionCodeFrom(const QString &version)
{
    const QVector<int> segs = parseVersionSegments(version);
    const int maj = segs.size() > 0 ? segs.at(0) : 0;
    const int minv = segs.size() > 1 ? segs.at(1) : 0;
    const int pat = segs.size() > 2 ? segs.at(2) : 0;
    return maj * 10000 + minv * 100 + pat;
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

    qInfo() << "[UpdateService] Checking for updates at:" << url.toString() << "currentVersionCode:" << m_currentVersionCode;

    QNetworkRequest req(url);
    QNetworkReply *reply = m_nam.get(req);

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            qWarning() << "[UpdateService] Check failed:" << reply->errorString();
            emit checkFailed(reply->errorString());
            return;
        }

        QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        if (!doc.isObject()) {
            qWarning() << "[UpdateService] Invalid JSON in manifest";
            emit checkFailed(QStringLiteral("Invalid JSON in manifest"));
            return;
        }

        QJsonObject root = doc.object();
        UpdateInfo info;
        info.version = root.value(QStringLiteral("version")).toString().trimmed();
        info.versionCode = root.value(QStringLiteral("versionCode")).toInt(0);
        info.releasedAt = root.value(QStringLiteral("releasedAt")).toString();
        info.notes = root.value(QStringLiteral("notes")).toString();

        QJsonObject platforms = root.value(QStringLiteral("platforms")).toObject();
        QJsonObject androidObj = platforms.value(QStringLiteral("android-arm64")).toObject();
        if (androidObj.isEmpty()) {
            // Check direct apkUrl format as fallback
            QString fallbackUrl = root.value(QStringLiteral("apkUrl")).toString();
            if (!fallbackUrl.isEmpty()) {
                info.androidArtifact.url = QUrl(fallbackUrl);
            }
        } else {
            info.androidArtifact.url = QUrl(androidObj.value(QStringLiteral("url")).toString());
            info.androidArtifact.sha256 = androidObj.value(QStringLiteral("sha256")).toString().trimmed().toLower();
            info.androidArtifact.size = static_cast<qint64>(androidObj.value(QStringLiteral("size")).toDouble(0));
        }

        const bool available = isUpdateAvailable(info, m_currentVersion, m_currentVersionCode);

        qInfo() << "[UpdateService] Update checked. Available:" << available
                << "remote:" << info.version << "installed:" << m_currentVersion
                << "remoteCode:" << info.versionCode << "currentCode:" << m_currentVersionCode;
        emit updateChecked(available, info);
    });
}

void UpdateService::downloadUpdate(const UpdateArtifact &artifact, const QString &targetPath)
{
    if (!artifact.url.isValid()) {
        emit downloadFailed(QStringLiteral("Invalid download URL"));
        return;
    }

    QDir().mkpath(QFileInfo(targetPath).dir().absolutePath());
    const QString partPath = targetPath + QStringLiteral(".part");
    QFile::remove(partPath);

    QFile *file = new QFile(partPath);
    if (!file->open(QIODevice::WriteOnly)) {
        delete file;
        emit downloadFailed(QStringLiteral("Cannot write to target file"));
        return;
    }

    QNetworkRequest req(artifact.url);
    QNetworkReply *reply = m_nam.get(req);

    connect(reply, &QNetworkReply::readyRead, this, [file, reply]() {
        file->write(reply->readAll());
    });

    connect(reply, &QNetworkReply::downloadProgress, this, [this](qint64 rcv, qint64 total) {
        emit downloadProgress(rcv, total);
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply, file, targetPath, partPath, artifact]() {
        reply->deleteLater();
        file->flush();
        file->close();
        delete file;

        if (reply->error() != QNetworkReply::NoError) {
            QFile::remove(partPath);
            emit downloadFailed(reply->errorString());
            return;
        }

        if (!artifact.sha256.isEmpty()) {
            QFile checkFile(partPath);
            if (checkFile.open(QIODevice::ReadOnly)) {
                QCryptographicHash hash(QCryptographicHash::Sha256);
                if (hash.addData(&checkFile)) {
                    QString actualHash = QString::fromLatin1(hash.result().toHex()).toLower();
                    if (actualHash != artifact.sha256) {
                        checkFile.close();
                        QFile::remove(partPath);
                        emit downloadFailed(QStringLiteral("SHA-256 checksum mismatch"));
                        return;
                    }
                }
            }
        }

        QFile::remove(targetPath);
        if (!QFile::rename(partPath, targetPath)) {
            emit downloadFailed(QStringLiteral("Failed to rename downloaded file"));
            return;
        }

        emit downloadFinished(targetPath);
    });
}
