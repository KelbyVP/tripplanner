#include "CaptionsManifest.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

bool CaptionsManifest::load(const QString &path)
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
        CaptionEntry entry;
        entry.text = obj.value(QStringLiteral("text")).toString();
        entry.sha256 = obj.value(QStringLiteral("sha256")).toString();
        entry.subjectKey = obj.value(QStringLiteral("subject_key")).toString();
        m_entries.insert(it.key(), entry);
    }
    return true;
}

CaptionEntry CaptionsManifest::entry(const QDate &date) const
{
    if (!date.isValid())
        return {};
    return m_entries.value(date.toString(QStringLiteral("yyyy-MM-dd")));
}
