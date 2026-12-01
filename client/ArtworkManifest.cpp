#include "ArtworkManifest.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

bool ArtworkManifest::load(const QString &path)
{
    m_entries.clear();
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
        return false;
    const QJsonObject entries = document.object().value(QStringLiteral("entries")).toObject();
    for (auto it = entries.begin(); it != entries.end(); ++it) {
        const QJsonObject obj = it.value().toObject();
        ArtworkEntry entry;
        entry.file = obj.value(QStringLiteral("file")).toString();
        entry.w = obj.value(QStringLiteral("w")).toInt();
        entry.h = obj.value(QStringLiteral("h")).toInt();
        entry.sha256 = obj.value(QStringLiteral("sha256")).toString();
        m_entries.insert(it.key(), entry);
    }
    return true;
}
