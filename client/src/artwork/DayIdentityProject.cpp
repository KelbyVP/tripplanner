#include "DayIdentityProject.h"

#include <QJsonValue>

#include <algorithm>

QDate parsePbDate(const QString &value)
{
    const QString iso = value.size() >= 10 ? value.left(10) : value;
    return QDate::fromString(iso, Qt::ISODate);
}

QString composePortTitle(const QString &placeName, const QString &country)
{
    const QString place = placeName.trimmed();
    if (place.isEmpty())
        return {};
    const QString region = country.trimmed();
    if (region.isEmpty())
        return place;
    return place + QStringLiteral(", ") + region;
}

int dayNumber(QDate start, QDate date)
{
    if (!start.isValid() || !date.isValid())
        return 0;
    return start.daysTo(date) + 1;
}

int dayCount(QDate start, QDate end)
{
    if (!start.isValid() || !end.isValid())
        return 0;
    return start.daysTo(end) + 1;
}

QString firstVehicleName(const QJsonArray &segmentItems)
{
    struct Item {
        QString start;
        QString name;
    };
    QVector<Item> items;
    items.reserve(segmentItems.size());
    for (const QJsonValue &value : segmentItems) {
        if (!value.isObject())
            continue;
        const QJsonObject obj = value.toObject();
        items.push_back({obj.value(QStringLiteral("start")).toString(),
                         obj.value(QStringLiteral("vehicle_name")).toString().trimmed()});
    }
    std::sort(items.begin(), items.end(),
              [](const Item &a, const Item &b) { return a.start < b.start; });
    for (const Item &item : items) {
        if (!item.name.isEmpty())
            return item.name;
    }
    return {};
}

DayIdentityRow projectRow(const DayIdentityTrip &trip, const QJsonObject &dayJson)
{
    DayIdentityRow row;
    row.id = dayJson.value(QStringLiteral("id")).toString();
    row.date = parsePbDate(dayJson.value(QStringLiteral("date")).toString());
    row.kind = dayJson.value(QStringLiteral("kind")).toString();
    row.placeName = dayJson.value(QStringLiteral("place_name")).toString();
    row.country = dayJson.value(QStringLiteral("country")).toString();
    row.scope = dayJson.value(QStringLiteral("scope")).toString();
    const QJsonValue offset = dayJson.value(QStringLiteral("segment_time_offset_min"));
    if (offset.isDouble())
        row.segmentTimeOffsetMin = offset.toInt();
    row.portTitle = composePortTitle(row.placeName, row.country);
    row.dayNumber = dayNumber(trip.start, row.date);
    return row;
}

DayIdentitySnapshot projectSnapshot(const QJsonObject &tripJson,
                                    const QJsonArray &dayItems,
                                    const QJsonArray &segmentItems,
                                    QDate liveDate)
{
    DayIdentitySnapshot snap;
    snap.liveDate = liveDate;
    snap.trip.id = tripJson.value(QStringLiteral("id")).toString();
    snap.trip.name = tripJson.value(QStringLiteral("name")).toString();
    snap.trip.reservation = tripJson.value(QStringLiteral("reservation")).toString();
    snap.trip.start = parsePbDate(tripJson.value(QStringLiteral("start")).toString());
    snap.trip.end = parsePbDate(tripJson.value(QStringLiteral("end")).toString());
    snap.trip.vehicleName = firstVehicleName(segmentItems);
    if (snap.trip.vehicleName.isEmpty())
        snap.trip.vehicleName = tripJson.value(QStringLiteral("vehicle_name")).toString();
    snap.trip.dayCount = dayCount(snap.trip.start, snap.trip.end);

    snap.days.reserve(dayItems.size());
    for (const QJsonValue &value : dayItems) {
        if (!value.isObject())
            continue;
        DayIdentityRow row = projectRow(snap.trip, value.toObject());
        if (!row.date.isValid())
            continue;
        snap.days.append(row);
    }
    std::sort(snap.days.begin(), snap.days.end(),
              [](const DayIdentityRow &a, const DayIdentityRow &b) {
                  return a.date < b.date;
              });
    if (snap.trip.dayCount == 0)
        snap.trip.dayCount = snap.days.size();
    return snap;
}
