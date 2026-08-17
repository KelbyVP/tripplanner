#include "DayIdentityProject.h"

#include <algorithm>

QDate parsePbDate(const QString &raw)
{
    const QString iso = raw.left(10);
    if (iso.size() != 10)
        return {};
    return QDate::fromString(iso, Qt::ISODate);
}

QString composePortTitle(const QString &portName, const QString &country)
{
    const QString port = portName.trimmed();
    if (port.isEmpty())
        return {};
    const QString land = country.trimmed();
    if (land.isEmpty())
        return port;
    return port + QStringLiteral(", ") + land;
}

int dayNumber(const QDate &start, const QDate &date)
{
    if (!start.isValid() || !date.isValid())
        return 0;
    return start.daysTo(date) + 1;
}

int dayCount(const QDate &start, const QDate &end)
{
    if (!start.isValid() || !end.isValid())
        return 0;
    return start.daysTo(end) + 1;
}

DayIdentityRow projectRow(const DayIdentityTrip &trip, const QJsonObject &dayJson)
{
    DayIdentityRow row;
    row.id = dayJson.value(QStringLiteral("id")).toString();
    row.date = parsePbDate(dayJson.value(QStringLiteral("date")).toString());
    row.kind = dayJson.value(QStringLiteral("kind")).toString();
    row.portName = dayJson.value(QStringLiteral("port_name")).toString();
    row.country = dayJson.value(QStringLiteral("country")).toString();
    row.scope = dayJson.value(QStringLiteral("scope")).toString();
    const QJsonValue offset = dayJson.value(QStringLiteral("ship_time_offset_min"));
    row.shipTimeOffsetMin = offset.isDouble() ? offset.toInt() : 0;
    row.portTitle = composePortTitle(row.portName, row.country);
    row.dayNumber = dayNumber(trip.start, row.date);
    return row;
}

DayIdentitySnapshot projectSnapshot(const QJsonObject &tripJson,
                                    const QJsonArray &dayItems,
                                    const QDate &liveDate)
{
    DayIdentitySnapshot snap;
    snap.trip.id = tripJson.value(QStringLiteral("id")).toString();
    snap.trip.name = tripJson.value(QStringLiteral("name")).toString();
    snap.trip.ship = tripJson.value(QStringLiteral("ship")).toString();
    snap.trip.reservation = tripJson.value(QStringLiteral("reservation")).toString();
    snap.trip.start = parsePbDate(tripJson.value(QStringLiteral("start")).toString());
    snap.trip.end = parsePbDate(tripJson.value(QStringLiteral("end")).toString());
    snap.liveDate = liveDate;

    for (const QJsonValue &value : dayItems) {
        if (!value.isObject())
            continue;
        DayIdentityRow row = projectRow(snap.trip, value.toObject());
        if (!row.date.isValid())
            continue;
        snap.days.push_back(row);
    }
    std::sort(snap.days.begin(), snap.days.end(),
              [](const DayIdentityRow &a, const DayIdentityRow &b) {
                  return a.date < b.date;
              });

    const int span = dayCount(snap.trip.start, snap.trip.end);
    snap.trip.dayCount = span > 0 ? span : snap.days.size();
    return snap;
}
