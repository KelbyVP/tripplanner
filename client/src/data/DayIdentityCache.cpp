#include "DayIdentityCache.h"

#include "DayIdentityProject.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

namespace {

const QString kFormatVersionKey = QStringLiteral("formatVersion");
const QString kFileName = QStringLiteral("last-good.json");

QString cachePath(const QString &root)
{
    return QDir(root).filePath(kFileName);
}

QString isoDate(const QDate &date)
{
    return date.isValid() ? date.toString(Qt::ISODate) : QString();
}

} // namespace

DayIdentityCache::DayIdentityCache(const QString &root)
    : m_root(QDir::cleanPath(QFileInfo(root).absoluteFilePath()))
{
}

QJsonObject DayIdentityCache::toServerJson(const DayIdentitySnapshot &snapshot)
{
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), snapshot.trip.id);
    trip.insert(QStringLiteral("name"), snapshot.trip.name);
    trip.insert(QStringLiteral("ship"), snapshot.trip.ship);
    trip.insert(QStringLiteral("reservation"), snapshot.trip.reservation);
    trip.insert(QStringLiteral("start"), isoDate(snapshot.trip.start));
    trip.insert(QStringLiteral("end"), isoDate(snapshot.trip.end));

    QJsonArray days;
    for (const DayIdentityRow &row : snapshot.days) {
        QJsonObject day;
        day.insert(QStringLiteral("id"), row.id);
        day.insert(QStringLiteral("date"), isoDate(row.date));
        day.insert(QStringLiteral("kind"), row.kind);
        day.insert(QStringLiteral("port_name"), row.portName);
        day.insert(QStringLiteral("country"), row.country);
        day.insert(QStringLiteral("scope"), row.scope);
        day.insert(QStringLiteral("ship_time_offset_min"), row.shipTimeOffsetMin);
        days.append(day);
    }

    QJsonObject obj;
    obj.insert(kFormatVersionKey, kFormatVersion);
    obj.insert(QStringLiteral("trip"), trip);
    obj.insert(QStringLiteral("liveDate"), isoDate(snapshot.liveDate));
    obj.insert(QStringLiteral("days"), days);
    return obj;
}

bool DayIdentityCache::fromServerJson(const QJsonObject &obj, DayIdentitySnapshot *out)
{
    if (!out)
        return false;
    if (obj.value(kFormatVersionKey).toInt() != kFormatVersion)
        return false;

    const QJsonValue daysValue = obj.value(QStringLiteral("days"));
    if (!daysValue.isArray())
        return false;
    const QJsonArray days = daysValue.toArray();
    if (days.isEmpty())
        return false;

    const QJsonObject trip = obj.value(QStringLiteral("trip")).toObject();
    const QDate liveDate = parsePbDate(obj.value(QStringLiteral("liveDate")).toString());
    DayIdentitySnapshot snap = projectSnapshot(trip, days, liveDate);
    if (snap.days.isEmpty())
        return false;
    *out = snap;
    return true;
}

bool DayIdentityCache::read(DayIdentitySnapshot *out) const
{
    if (!out)
        return false;

    QFile f(cachePath(m_root));
    if (!f.open(QIODevice::ReadOnly))
        return false;

    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        return false;
    return fromServerJson(doc.object(), out);
}

bool DayIdentityCache::write(const DayIdentitySnapshot &snapshot)
{
    if (snapshot.days.isEmpty())
        return false;

    if (!QDir(m_root).exists() && !QDir().mkpath(m_root))
        return false;

    QFile f(cachePath(m_root));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const QByteArray json = QJsonDocument(toServerJson(snapshot)).toJson(QJsonDocument::Indented);
    const bool ok = f.write(json) == json.size();
    f.close();
    return ok;
}
