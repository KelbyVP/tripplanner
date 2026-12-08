#include "UpdateFeed.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

namespace UpdateFeed {

namespace {

UpdateArtifact parsePlatformArtifact(const QJsonObject &obj, const QString &fallbackUrl)
{
    UpdateArtifact out;
    if (obj.isEmpty()) {
        const QString trimmed = fallbackUrl.trimmed();
        if (!trimmed.isEmpty())
            out.url = QUrl(trimmed);
        return out;
    }
    out.url = QUrl(obj.value(QStringLiteral("url")).toString().trimmed());
    out.sha256 = obj.value(QStringLiteral("sha256")).toString().trimmed().toLower();
    out.size = static_cast<qint64>(obj.value(QStringLiteral("size")).toDouble(0));
    return out;
}

} // namespace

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
    info->androidArtifact = parsePlatformArtifact(
        platforms.value(QStringLiteral("android-arm64")).toObject(),
        root.value(QStringLiteral("apkUrl")).toString());
    info->windowsArtifact = parsePlatformArtifact(
        platforms.value(QStringLiteral("windows-x64")).toObject(),
        root.value(QStringLiteral("windowsUrl")).toString());
    return true;
}

} // namespace UpdateFeed
