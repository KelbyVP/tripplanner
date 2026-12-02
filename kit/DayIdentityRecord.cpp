#include "DayIdentityRecord.h"

#include <QJsonArray>
#include <QJsonValue>

namespace {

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
                row.segmentTimeOffsetMin.has_value()
                    ? QJsonValue(row.segmentTimeOffsetMin.value())
                    : QJsonValue());
    json.insert(QStringLiteral("arrival"), row.arrival);
    json.insert(QStringLiteral("gangway_open"), row.gangwayOpen);
    json.insert(QStringLiteral("all_aboard"), row.allAboardHhmm);
    json.insert(QStringLiteral("tender"), row.tender);
    json.insert(QStringLiteral("tender_out_min"), row.tenderOutMin);
    json.insert(QStringLiteral("tender_back_min"), row.tenderBackMin);
    json.insert(QStringLiteral("gangway_queue_min"), row.gangwayQueueMin);
    return json;
}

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

namespace DayIdentityRecord {

QJsonObject toJson(const DayIdentitySnapshot &snapshot)
{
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
    record.insert(QStringLiteral("segments"), segments);
    return record;
}

} // namespace DayIdentityRecord
