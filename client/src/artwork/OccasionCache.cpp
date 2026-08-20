#include "OccasionCache.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>

OccasionCache::OccasionCache(const QString &directory)
    : m_path(QDir(directory).filePath(QStringLiteral("last-good.json")))
{
}

bool OccasionCache::write(const QJsonObject &root)
{
    const QFileInfo info(m_path);
    if (!QDir().mkpath(info.absolutePath()))
        return false;

    QFile f(m_path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Indented);
    const bool ok = f.write(json) == json.size();
    f.close();
    return ok;
}

bool OccasionCache::read(QJsonObject *out) const
{
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        return false;
    *out = doc.object();
    return true;
}

void OccasionCache::upsertDay(const QString &isoDate,
                              const QString &dayId,
                              const QJsonArray &items)
{
    QJsonObject root;
    if (!read(&root))
        root = QJsonObject();
    root.insert(QStringLiteral("mapper_version"), 1);
    QJsonObject day;
    day.insert(QStringLiteral("day_id"), dayId);
    day.insert(QStringLiteral("items"), items);
    root.insert(isoDate, day);
    write(root);
}

QJsonArray OccasionCache::itemsFor(const QString &isoDate) const
{
    QJsonObject root;
    if (!read(&root))
        return {};
    return root.value(isoDate).toObject().value(QStringLiteral("items")).toArray();
}

QString OccasionCache::dayIdFor(const QString &isoDate) const
{
    QJsonObject root;
    if (!read(&root))
        return {};
    return root.value(isoDate).toObject().value(QStringLiteral("day_id")).toString();
}
