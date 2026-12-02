#pragma once

#include "TravelItemForm.h"

#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

class QNetworkAccessManager;
class TravelItemEditor;
class TravelItemStore;

class TravelItemViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Travel)
    QML_SINGLETON

    Q_PROPERTY(QString activeFilter READ activeFilter WRITE setActiveFilter NOTIFY activeFilterChanged)
    Q_PROPERTY(QString activeTravelerId READ activeTravelerId WRITE setActiveTravelerId NOTIFY activeTravelerIdChanged)
    Q_PROPERTY(bool isSyncing READ isSyncing NOTIFY isSyncingChanged)
    Q_PROPERTY(QStringList availableTravelers READ availableTravelers CONSTANT)
    Q_PROPERTY(int revision READ revision NOTIFY itemsUpdated)
    Q_PROPERTY(QString lastSyncError READ lastSyncError NOTIFY lastSyncErrorChanged)
    Q_PROPERTY(bool isLookingUpFlight READ isLookingUpFlight NOTIFY isLookingUpFlightChanged)
    Q_PROPERTY(TravelItemForm *form READ form CONSTANT)
    Q_PROPERTY(TravelItemEditor *editor READ editor CONSTANT)

public:
    explicit TravelItemViewModel(QObject *parent = nullptr);
    explicit TravelItemViewModel(TravelItemStore *store, QObject *parent = nullptr);
    static TravelItemViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    void setStore(TravelItemStore *store);

    QString activeFilter() const { return m_activeFilter; }
    void setActiveFilter(const QString &filter);

    QString activeTravelerId() const { return m_activeTravelerId; }
    void setActiveTravelerId(const QString &travelerId);

    bool isSyncing() const;
    bool isLookingUpFlight() const { return m_isLookingUpFlight; }
    QString lastSyncError() const;
    QStringList availableTravelers() const;
    int revision() const { return m_revision; }

    Q_INVOKABLE QVariantList itemsForDate(const QString &date) const;
    Q_INVOKABLE QVariantMap itemById(const QString &id) const;
    Q_INVOKABLE double pinX(int index, int stopCount, double width) const;

    TravelItemForm *form() const { return m_form; }
    TravelItemEditor *editor() const { return m_editor; }

    Q_INVOKABLE void lookupFlight(const QString &airline, const QString &flightNumber, const QString &date = QString());

    Q_INVOKABLE void saveFlight(const QString &id,
                                const QString &date,
                                const QString &travelerId,
                                const QString &airline,
                                const QString &flightNumber,
                                const QString &departureAirport,
                                const QString &departureTime,
                                const QString &arrivalAirport,
                                const QString &arrivalTime,
                                const QString &confirmation,
                                const QString &seat,
                                const QString &notes);

    Q_INVOKABLE void saveFlightWithLegs(const QString &id,
                                        const QString &date,
                                        const QString &travelerId,
                                        const QString &airline,
                                        const QString &flightNumber,
                                        const QString &confirmation,
                                        const QString &seat,
                                        const QString &notes,
                                        const QVariantList &legs);

    Q_INVOKABLE void saveHotel(const QString &id,
                               const QString &checkInDate,
                               const QString &checkOutDate,
                               const QString &travelerId,
                               const QString &hotelName,
                               const QString &address,
                               const QString &confirmation,
                               const QString &roomType,
                               const QString &notes);

    Q_INVOKABLE void deleteItem(const QString &id);
    Q_INVOKABLE void cloneForTraveler(const QString &id, const QString &targetTravelerId, const QString &newSeat);
    Q_INVOKABLE QString shareText(const QString &id) const;
    Q_INVOKABLE void shareItem(const QString &id);
    Q_INVOKABLE void refresh();

signals:
    void activeFilterChanged();
    void activeTravelerIdChanged();
    void isSyncingChanged();
    void isLookingUpFlightChanged();
    void itemsUpdated();
    void lastSyncErrorChanged();
    void flightLookupCompleted(bool success, const QVariantMap &result, const QString &error);

private:
    void finishLookup(bool success, const QVariantMap &result, const QString &error);
    QString resolvedTravelerId() const;

    QString m_activeFilter{QStringLiteral("mine")}; // "mine" or "all"
    QString m_activeTravelerId;
    int m_revision{0};
    bool m_isLookingUpFlight{false};
    TravelItemStore *m_store{nullptr};
    TravelItemForm *m_form{nullptr};
    TravelItemEditor *m_editor{nullptr};
    // Lives with this model. A lookup must not build its own manager.
    QNetworkAccessManager *m_flightNam{nullptr};
};
