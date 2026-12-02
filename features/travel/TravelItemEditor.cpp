#include "TravelItemEditor.h"

#include "TravelItemViewModel.h"

#include <QVariantMap>

TravelItemEditor::TravelItemEditor(TravelItemViewModel *travel, QObject *parent)
    : QObject(parent)
    , m_travel(travel)
{
}

void TravelItemEditor::save(const QString &itemType,
                            const QString &id,
                            const QString &date,
                            const QString &endDate,
                            const QString &travelerId,
                            const QString &airline,
                            const QString &flightNumber,
                            const QString &departureAirport,
                            const QString &departureTime,
                            const QString &arrivalAirport,
                            const QString &arrivalTime,
                            const QString &confirmation,
                            const QString &seat,
                            const QString &notes,
                            const QString &hotelName,
                            const QString &address,
                            const QVariantList &legs)
{
    if (!m_travel)
        return;
    if (itemType == QLatin1String("flight")) {
        QVariantList finalLegs = legs;
        if (finalLegs.isEmpty()) {
            QVariantMap leg;
            leg.insert(QStringLiteral("legIndex"), 1);
            leg.insert(QStringLiteral("airline"), airline);
            leg.insert(QStringLiteral("flightNumber"), flightNumber);
            leg.insert(QStringLiteral("departureAirport"), departureAirport);
            leg.insert(QStringLiteral("departureCity"), departureAirport);
            leg.insert(QStringLiteral("departureTime"), departureTime);
            leg.insert(QStringLiteral("arrivalAirport"), arrivalAirport);
            leg.insert(QStringLiteral("arrivalCity"), arrivalAirport);
            leg.insert(QStringLiteral("arrivalTime"), arrivalTime);
            leg.insert(QStringLiteral("seat"), seat);
            finalLegs.append(leg);
        }
        m_travel->saveFlightWithLegs(id, date, travelerId, airline, flightNumber,
                                     confirmation, seat, notes, finalLegs);
        return;
    }
    m_travel->saveHotel(id, date, endDate, travelerId, hotelName, address,
                        confirmation, QString(), notes);
}
