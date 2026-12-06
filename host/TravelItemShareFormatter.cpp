#include "TravelItemShareFormatter.h"

#include <QJsonObject>

namespace {

QString displayNameForTraveler(const QString &travelerId)
{
    if (travelerId == QLatin1String("kelby"))
        return QStringLiteral("Kelby");
    if (travelerId == QLatin1String("jill"))
        return QStringLiteral("Jill");
    if (travelerId == QLatin1String("clint"))
        return QStringLiteral("Clint");
    if (travelerId == QLatin1String("dawnell"))
        return QStringLiteral("Dawnell");
    return QStringLiteral("Everyone");
}

} // namespace

namespace TravelItemShareFormatter {

QString format(const TravelItem &item)
{
    if (item.id.isEmpty())
        return {};

    const QJsonObject data = item.data();
    QString text;
    if (item.itemType == QLatin1String("flight")) {
        text = QStringLiteral("Are We There Yet Flight Info (%1):\n"
                              "%2 %3\n"
                              "Date: %4\n"
                              "Departure: %5 %6\n"
                              "Arrival: %7 %8\n")
                   .arg(displayNameForTraveler(item.travelerId),
                        data.value(QStringLiteral("airline")).toString(),
                        data.value(QStringLiteral("flightNumber")).toString(),
                        item.date,
                        data.value(QStringLiteral("departureAirport")).toString(),
                        data.value(QStringLiteral("departureTime")).toString(),
                        data.value(QStringLiteral("arrivalAirport")).toString(),
                        data.value(QStringLiteral("arrivalTime")).toString());
        const QString seat = data.value(QStringLiteral("seat")).toString();
        if (!seat.isEmpty())
            text += QStringLiteral("Seat: %1\n").arg(seat);
        const QString conf = data.value(QStringLiteral("confirmation")).toString();
        if (!conf.isEmpty())
            text += QStringLiteral("Confirmation: %1\n").arg(conf);
    } else {
        text = QStringLiteral("Are We There Yet Hotel Info (%1):\n"
                              "%2\n"
                              "Check-in: %3\n"
                              "Check-out: %4\n"
                              "Address: %5\n")
                   .arg(displayNameForTraveler(item.travelerId),
                        data.value(QStringLiteral("hotelName")).toString(),
                        item.date,
                        item.endDate,
                        data.value(QStringLiteral("address")).toString());
        const QString conf = data.value(QStringLiteral("confirmation")).toString();
        if (!conf.isEmpty())
            text += QStringLiteral("Confirmation: %1\n").arg(conf);
    }

    const QString notes = data.value(QStringLiteral("notes")).toString();
    if (!notes.isEmpty())
        text += QStringLiteral("Notes: %1\n").arg(notes);
    return text.trimmed();
}

} // namespace TravelItemShareFormatter
