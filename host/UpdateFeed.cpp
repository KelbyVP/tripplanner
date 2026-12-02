#include "UpdateFeed.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

namespace UpdateFeed {

bool fromManifest(const QByteArray &bytes, UpdateInfo *info, QString *error)
{
    const QJsonDocument doc = QJsonDocument::fromJson(bytes);
    if (!doc.isObject()) {
        if (error)
            *error = QStringLiteral("Invalid JSON in manifest");
        return false;
    }
    if (!info)
        return false;

    const QJsonObject root = doc.object();
    info->version = root.value(QStringLiteral("version")).toString().trimmed();
    info->versionCode = root.value(QStringLiteral("versionCode")).toInt(0);
    info->releasedAt = root.value(QStringLiteral("releasedAt")).toString();
    info->notes = root.value(QStringLiteral("notes")).toString();

    const QJsonObject platforms = root.value(QStringLiteral("platforms")).toObject();
    const QJsonObject androidObj = platforms.value(QStringLiteral("android-arm64")).toObject();
    if (androidObj.isEmpty()) {
        const QString fallbackUrl = root.value(QStringLiteral("apkUrl")).toString();
        if (!fallbackUrl.isEmpty())
            info->androidArtifact.url = QUrl(fallbackUrl);
    } else {
        info->androidArtifact.url = QUrl(androidObj.value(QStringLiteral("url")).toString());
        info->androidArtifact.sha256 =
            androidObj.value(QStringLiteral("sha256")).toString().trimmed().toLower();
        info->androidArtifact.size =
            static_cast<qint64>(androidObj.value(QStringLiteral("size")).toDouble(0));
    }
    return true;
}

} // namespace UpdateFeed
