#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>

class TravelItemViewModel;

// Turns the sheet's current fields into a flight or hotel save. An empty
// leg list becomes one manual leg from those fields.
class TravelItemEditor : public QObject
{
    Q_OBJECT

public:
    explicit TravelItemEditor(TravelItemViewModel *travel, QObject *parent = nullptr);

    Q_INVOKABLE void save(const QString &itemType,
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
                          const QVariantList &legs);

private:
    TravelItemViewModel *m_travel;
};
