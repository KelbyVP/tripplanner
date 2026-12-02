#include "TravelItemForm.h"

TravelItemForm::TravelItemForm(QObject *parent)
    : QObject(parent)
{
}

QString TravelItemForm::partnerOf(const QString &travelerId)
{
    if (travelerId == QLatin1String("kelby"))
        return QStringLiteral("jill");
    if (travelerId == QLatin1String("jill"))
        return QStringLiteral("kelby");
    if (travelerId == QLatin1String("clint"))
        return QStringLiteral("dawnell");
    if (travelerId == QLatin1String("dawnell"))
        return QStringLiteral("clint");
    return QStringLiteral("jill");
}

QString TravelItemForm::field(const QVariantMap &item, const char *key) const
{
    const QVariant value = item.value(QString::fromLatin1(key));
    return value.isValid() ? value.toString() : QString();
}

void TravelItemForm::clearFields()
{
    m_airline.clear();
    m_flightNumber.clear();
    m_departureAirport.clear();
    m_departureTime.clear();
    m_arrivalAirport.clear();
    m_arrivalTime.clear();
    m_seat.clear();
    m_confirmation.clear();
    m_notes.clear();
    m_hotelName.clear();
    m_address.clear();
    m_endDate.clear();
    m_flightLegs.clear();
    m_showManual = false;
}

void TravelItemForm::loadItem(const QVariantMap &item)
{
    m_editingId = field(item, "id");
    m_itemDate = field(item, "date");
    m_itemType = field(item, "itemType");
    if (m_itemType.isEmpty())
        m_itemType = QStringLiteral("flight");
    m_selectedTraveler = field(item, "travelerId");
    const QVariant legs = item.value(QStringLiteral("legs"));
    m_flightLegs = legs.canConvert<QVariantList>() ? legs.toList() : QVariantList();
    m_showManual = m_flightLegs.isEmpty();
    m_airline = field(item, "airline");
    m_flightNumber = field(item, "flightNumber");
    m_departureAirport = field(item, "departureAirport");
    m_departureTime = field(item, "departureTime");
    m_arrivalAirport = field(item, "arrivalAirport");
    m_arrivalTime = field(item, "arrivalTime");
    m_seat = field(item, "seat");
    m_confirmation = field(item, "confirmation");
    m_notes = field(item, "notes");
    m_hotelName = field(item, "hotelName");
    m_address = field(item, "address");
    m_endDate = field(item, "endDate");
}

void TravelItemForm::beginNew(const QString &date, const QString &type, const QString &travelerId)
{
    m_cloning = false;
    m_editingId.clear();
    m_itemDate = date;
    m_itemType = type.isEmpty() ? QStringLiteral("flight") : type;
    m_selectedTraveler = travelerId.isEmpty() ? QStringLiteral("all") : travelerId;
    clearFields();
    emit formReset();
}

void TravelItemForm::beginEdit(const QVariantMap &item)
{
    if (field(item, "id").isEmpty())
        return;
    m_cloning = false;
    loadItem(item);
    emit formReset();
}

void TravelItemForm::beginClone(const QVariantMap &item)
{
    if (field(item, "id").isEmpty())
        return;
    loadItem(item);
    m_cloning = true;
    m_editingId.clear();
    m_selectedTraveler = partnerOf(m_selectedTraveler);
    m_seat.clear();
    emit formReset();
}
