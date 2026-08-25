#include "DayIdentityCache.h"

#include "DayIdentityProject.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

namespace {

const QString kFileName = QStringLiteral("last-good.json");

QString isoOrEmpty(const QDate &date)
{
    return date.isValid() ? date.toString(Qt::ISODate) : QString();
}

QJsonObject tripObject(const DayIdentityTrip &trip)
{
    QJsonObject json;
    json.insert(QStringLiteral("id"), trip.id);
    json.insert(QStringLiteral("name"), trip.name);
    json.insert(QStringLiteral("ship"), trip.ship);
    json.insert(QStringLiteral("reservation"), trip.reservation);
    json.insert(QStringLiteral("start"), isoOrEmpty(trip.start));
    json.insert(QStringLiteral("end"), isoOrEmpty(trip.end));
    return json;
}

/// Server fields only. dayCount, portTitle and dayNumber are derived on read.
///
/// An absent ship-time offset writes JSON null rather than dropping the key, so
/// the day object's key set never varies with the data (K26 pins it as one
/// literal list) and projection reads the null straight back as nullopt (C13).
QJsonObject dayObject(const DayIdentityRow &row)
{
    QJsonObject json;
    json.insert(QStringLiteral("id"), row.id);
    json.insert(QStringLiteral("date"), isoOrEmpty(row.date));
    json.insert(QStringLiteral("kind"), row.kind);
    json.insert(QStringLiteral("port_name"), row.portName);
    json.insert(QStringLiteral("country"), row.country);
    json.insert(QStringLiteral("scope"), row.scope);
    json.insert(QStringLiteral("ship_time_offset_min"),
                row.shipTimeOffsetMin.has_value() ? QJsonValue(row.shipTimeOffsetMin.value())
                                                  : QJsonValue());
    // Brief 12 K9. Seven named keys under the SERVER column names, so read()'s
    // re-projection through projectRow needs no second deserializer and no
    // second spelling of any of them. Never an untyped extra bag: a bag would
    // let a field reach the file without a type, which is the shape a fixture
    // key invented in tests/schema/row_shape.js is now refused for.
    json.insert(QStringLiteral("arrival"), row.arrival);
    json.insert(QStringLiteral("gangway_open"), row.gangwayOpen);
    json.insert(QStringLiteral("all_aboard"), row.allAboardHhmm);
    json.insert(QStringLiteral("tender"), row.tender);
    json.insert(QStringLiteral("tender_out_min"), row.tenderOutMin);
    json.insert(QStringLiteral("tender_back_min"), row.tenderBackMin);
    json.insert(QStringLiteral("gangway_queue_min"), row.gangwayQueueMin);
    return json;
}

} // namespace

DayIdentityCache::DayIdentityCache(const QString &root)
    : m_root(QDir::cleanPath(QFileInfo(root).absoluteFilePath()))
{
}

QString DayIdentityCache::filePath() const
{
    return QDir(m_root).filePath(kFileName);
}

bool DayIdentityCache::write(const DayIdentitySnapshot &snapshot)
{
    if (snapshot.days.isEmpty())
        return false; // never persist an empty calendar over a good one
    if (!QDir(m_root).exists() && !QDir().mkpath(m_root))
        return false;

    QJsonArray days;
    for (const DayIdentityRow &row : snapshot.days)
        days.append(dayObject(row));

    QJsonObject root;
    root.insert(QStringLiteral("trip"), tripObject(snapshot.trip));
    root.insert(QStringLiteral("liveDate"), isoOrEmpty(snapshot.liveDate));
    root.insert(QStringLiteral("days"), days);

    QFile out(filePath());
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false; // a write fail leaves memory as it is
    const QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Indented);
    const bool ok = out.write(json) == json.size();
    out.close();
    return ok;
}

bool DayIdentityCache::read(DayIdentitySnapshot *out) const
{
    if (!out)
        return false;

    QFile file(filePath());
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!doc.isObject())
        return false;

    const QJsonObject root = doc.object();
    const QJsonValue daysValue = root.value(QStringLiteral("days"));
    if (!daysValue.isArray())
        return false;
    const QJsonArray days = daysValue.toArray();
    if (days.isEmpty())
        return false;

    // Projection re-runs, so portTitle and dayNumber come back without ever
    // having been on disk (K26).
    const DayIdentitySnapshot projected = DayIdentityProject::projectSnapshot(
        root.value(QStringLiteral("trip")).toObject(), days,
        DayIdentityProject::parsePbDate(root.value(QStringLiteral("liveDate")).toString()));
    if (projected.days.isEmpty())
        return false; // every stored row was unusable: a miss, not a blank day

    *out = projected;
    return true;
}
