#include "DayIdentityCache.h"

#include "DayIdentityProject.h"
#include "store/DeviceSchema.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>

namespace {

/// The one record in the calendar collection. The name the file used to
/// carry, kept: it is what a person reading the store sees, and there has
/// never been a second calendar on a device.
const QString kRowId = QStringLiteral("last-good");

QString isoOrEmpty(const QDate &date)
{
    return date.isValid() ? date.toString(Qt::ISODate) : QString();
}

QJsonObject tripObject(const DayIdentityTrip &trip)
{
    QJsonObject json;
    json.insert(QStringLiteral("id"), trip.id);
    json.insert(QStringLiteral("name"), trip.name);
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
    json.insert(QStringLiteral("place_name"), row.portName);
    json.insert(QStringLiteral("country"), row.country);
    json.insert(QStringLiteral("scope"), row.scope);
    json.insert(QStringLiteral("segment_time_offset_min"),
                row.segmentTimeOffsetMin.has_value() ? QJsonValue(row.segmentTimeOffsetMin.value())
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

/// K-12. Server fields only, under the server column names, exactly like a day
/// object - and deliberately NOT the resolved per-day vehicle name. Storing the
/// answer would make this writer a second author of it: the live path would
/// derive it from the segments and the cached path would trust a value nothing
/// re-checks. Storing the rows means read() re-runs the one covering rule.
QJsonObject segmentObject(const TripSegment &segment)
{
    QJsonObject json;
    json.insert(QStringLiteral("id"), segment.id);
    json.insert(QStringLiteral("kind"), segment.kind);
    json.insert(QStringLiteral("start"), isoOrEmpty(segment.start));
    json.insert(QStringLiteral("end"), isoOrEmpty(segment.end));
    json.insert(QStringLiteral("vehicle_name"), segment.vehicleName);
    return json;
}

} // namespace

DayIdentityCache::DayIdentityCache(const QString &root)
    : m_store(root)
{
}

QString DayIdentityCache::filePath() const
{
    return m_store.pathFor(DeviceSchema::tripCalendar());
}

bool DayIdentityCache::write(const DayIdentitySnapshot &snapshot)
{
    if (snapshot.days.isEmpty())
        return false; // never persist an empty calendar over a good one

    QJsonArray days;
    for (const DayIdentityRow &row : snapshot.days)
        days.append(dayObject(row));

    QJsonArray segments;
    for (const TripSegment &segment : snapshot.segments)
        segments.append(segmentObject(segment));

    QJsonObject record;
    record.insert(QStringLiteral("id"), kRowId);
    record.insert(QStringLiteral("trip"), tripObject(snapshot.trip));
    record.insert(QStringLiteral("live_date"), isoOrEmpty(snapshot.liveDate));
    record.insert(QStringLiteral("days"), days);
    // Always present, empty array included, so the record's key set never varies
    // with the data - the same rule K26 pins for the day object's keys.
    record.insert(QStringLiteral("segments"), segments);

    // Brief 13 F2, then TDD step 3.5. This used to open its own file with
    // QIODevice::Truncate, so a process killed mid-write left a truncated file
    // that read() then missed - and "last-good must never blank a painted
    // line" failed at exactly the moment it matters. The write is the shared
    // store's now: one declaration, one atomic commit, and a record the store
    // refuses is a record that changed nothing on disk.
    return m_store.records().upsert(DeviceSchema::tripCalendar(), record).ok();
}

bool DayIdentityCache::read(DayIdentitySnapshot *out) const
{
    if (!out)
        return false;

    const kvp::Result<QJsonObject> stored =
        m_store.records().get(DeviceSchema::tripCalendar(), kRowId);
    if (!stored.ok())
        return false;
    const QJsonObject record = stored.value();

    const QJsonValue daysValue = record.value(QStringLiteral("days"));
    if (!daysValue.isArray())
        return false;
    const QJsonArray days = daysValue.toArray();
    if (days.isEmpty())
        return false;

    // Projection re-runs, so portTitle and dayNumber come back without ever
    // having been on disk (K26).
    // A Brief 10 file, or one written before K-12, carries no `segments` key.
    // toArray() answers empty for it, which is exactly right: no segment covers
    // any day, so every row names no vehicle until the next successful refresh.
    const DayIdentitySnapshot projected = DayIdentityProject::projectSnapshot(
        record.value(QStringLiteral("trip")).toObject(), days,
        record.value(QStringLiteral("segments")).toArray(),
        DayIdentityProject::parsePbDate(record.value(QStringLiteral("live_date")).toString()));
    if (projected.days.isEmpty())
        return false; // every stored row was unusable: a miss, not a blank day

    *out = projected;
    return true;
}
