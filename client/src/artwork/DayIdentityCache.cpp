#include "DayIdentityCache.h"

#include "DayIdentityProject.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

DayIdentityCache::DayIdentityCache(const QString &directory)
    : m_path(QDir(directory).filePath(QStringLiteral("last-good.json")))
{
}

bool DayIdentityCache::write(const DayIdentitySnapshot &snapshot)
{
    const QFileInfo info(m_path);
    if (!QDir().mkpath(info.absolutePath()))
        return false;

    QJsonObject trip;
    trip.insert(QStringLiteral("id"), snapshot.trip.id);
    trip.insert(QStringLiteral("name"), snapshot.trip.name);
    trip.insert(QStringLiteral("vehicle_name"), snapshot.trip.vehicleName);
    trip.insert(QStringLiteral("reservation"), snapshot.trip.reservation);
    const QString start = snapshot.trip.start.isValid()
        ? snapshot.trip.start.toString(Qt::ISODate) : QString();
    const QString end = snapshot.trip.end.isValid()
        ? snapshot.trip.end.toString(Qt::ISODate) : QString();
    trip.insert(QStringLiteral("start"), start);
    trip.insert(QStringLiteral("end"), end);

    QJsonArray days;
    for (const DayIdentityRow &row : snapshot.days) {
        QJsonObject day;
        day.insert(QStringLiteral("id"), row.id);
        day.insert(QStringLiteral("date"),
                   row.date.isValid() ? row.date.toString(Qt::ISODate) : QString());
        day.insert(QStringLiteral("kind"), row.kind);
        day.insert(QStringLiteral("place_name"), row.placeName);
        day.insert(QStringLiteral("country"), row.country);
        day.insert(QStringLiteral("scope"), row.scope);
        day.insert(QStringLiteral("segment_time_offset_min"), row.segmentTimeOffsetMin);
        days.append(day);
    }

    QJsonObject root;
    root.insert(QStringLiteral("trip"), trip);
    root.insert(QStringLiteral("liveDate"),
                snapshot.liveDate.isValid()
                    ? snapshot.liveDate.toString(Qt::ISODate) : QString());
    root.insert(QStringLiteral("days"), days);

    QFile f(m_path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Indented);
    const bool ok = f.write(json) == json.size();
    f.close();
    return ok;
}

bool DayIdentityCache::read(DayIdentitySnapshot *out) const
{
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        return false;
    const QJsonObject root = doc.object();
    const QJsonValue daysVal = root.value(QStringLiteral("days"));
    if (!daysVal.isArray())
        return false;
    const QJsonArray days = daysVal.toArray();
    if (days.isEmpty())
        return false;
    *out = projectSnapshot(root.value(QStringLiteral("trip")).toObject(),
                           days,
                           QJsonArray(),
                           parsePbDate(root.value(QStringLiteral("liveDate")).toString()));
    return true;
}
