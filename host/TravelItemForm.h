#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

// The add / edit / clone field mapping that used to live in TravelItemSheet.qml.
// The sheet reads this object after beginNew, beginEdit, or beginClone.
class TravelItemForm : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString editingId READ editingId NOTIFY formReset)
    Q_PROPERTY(QString itemDate READ itemDate NOTIFY formReset)
    Q_PROPERTY(QString itemType READ itemType NOTIFY formReset)
    Q_PROPERTY(QString selectedTraveler READ selectedTraveler NOTIFY formReset)
    Q_PROPERTY(bool cloning READ cloning NOTIFY formReset)
    Q_PROPERTY(QVariantList flightLegs READ flightLegs NOTIFY formReset)
    Q_PROPERTY(bool showManualFlightDetails READ showManualFlightDetails NOTIFY formReset)
    Q_PROPERTY(QString airline READ airline NOTIFY formReset)
    Q_PROPERTY(QString flightNumber READ flightNumber NOTIFY formReset)
    Q_PROPERTY(QString departureAirport READ departureAirport NOTIFY formReset)
    Q_PROPERTY(QString departureTime READ departureTime NOTIFY formReset)
    Q_PROPERTY(QString arrivalAirport READ arrivalAirport NOTIFY formReset)
    Q_PROPERTY(QString arrivalTime READ arrivalTime NOTIFY formReset)
    Q_PROPERTY(QString seat READ seat NOTIFY formReset)
    Q_PROPERTY(QString confirmation READ confirmation NOTIFY formReset)
    Q_PROPERTY(QString notes READ notes NOTIFY formReset)
    Q_PROPERTY(QString hotelName READ hotelName NOTIFY formReset)
    Q_PROPERTY(QString address READ address NOTIFY formReset)
    Q_PROPERTY(QString endDate READ endDate NOTIFY formReset)

public:
    explicit TravelItemForm(QObject *parent = nullptr);

    // The clone partner. kelby/jill and clint/dawnell swap; anyone else clones to Jill.
    static QString partnerOf(const QString &travelerId);

    Q_INVOKABLE void beginNew(const QString &date, const QString &type, const QString &travelerId);
    Q_INVOKABLE void beginEdit(const QVariantMap &item);
    Q_INVOKABLE void beginClone(const QVariantMap &item);

    QString editingId() const { return m_editingId; }
    QString itemDate() const { return m_itemDate; }
    QString itemType() const { return m_itemType; }
    QString selectedTraveler() const { return m_selectedTraveler; }
    bool cloning() const { return m_cloning; }
    QVariantList flightLegs() const { return m_flightLegs; }
    bool showManualFlightDetails() const { return m_showManual; }
    QString airline() const { return m_airline; }
    QString flightNumber() const { return m_flightNumber; }
    QString departureAirport() const { return m_departureAirport; }
    QString departureTime() const { return m_departureTime; }
    QString arrivalAirport() const { return m_arrivalAirport; }
    QString arrivalTime() const { return m_arrivalTime; }
    QString seat() const { return m_seat; }
    QString confirmation() const { return m_confirmation; }
    QString notes() const { return m_notes; }
    QString hotelName() const { return m_hotelName; }
    QString address() const { return m_address; }
    QString endDate() const { return m_endDate; }

signals:
    void formReset();

private:
    void clearFields();
    void loadItem(const QVariantMap &item);
    QString field(const QVariantMap &item, const char *key) const;

    QString m_editingId;
    QString m_itemDate;
    QString m_itemType{QStringLiteral("flight")};
    QString m_selectedTraveler{QStringLiteral("all")};
    bool m_cloning{false};
    QVariantList m_flightLegs;
    bool m_showManual{false};
    QString m_airline;
    QString m_flightNumber;
    QString m_departureAirport;
    QString m_departureTime;
    QString m_arrivalAirport;
    QString m_arrivalTime;
    QString m_seat;
    QString m_confirmation;
    QString m_notes;
    QString m_hotelName;
    QString m_address;
    QString m_endDate;
};
