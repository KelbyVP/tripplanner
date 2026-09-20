#include "TravelItemViewModel.h"

#include "TravelItemStore.h"
#include "OnboardingViewModel.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>

#ifdef Q_OS_ANDROID
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#endif

namespace {

QString displayNameForTraveler(const QString &travelerId)
{
    if (travelerId == QLatin1String("kelby")) return QStringLiteral("Kelby");
    if (travelerId == QLatin1String("jill")) return QStringLiteral("Jill");
    if (travelerId == QLatin1String("clint")) return QStringLiteral("Clint");
    if (travelerId == QLatin1String("dawnell")) return QStringLiteral("Dawnell");
    return QStringLiteral("Everyone");
}

QVariantMap mapFromTravelItem(const TravelItem &item, const QString &myTravelerId)
{
    QVariantMap map;
    map[QStringLiteral("id")] = item.id;
    map[QStringLiteral("itemType")] = item.itemType;
    map[QStringLiteral("date")] = item.date;
    map[QStringLiteral("endDate")] = item.endDate;
    map[QStringLiteral("travelerId")] = item.travelerId;
    map[QStringLiteral("travelerName")] = displayNameForTraveler(item.travelerId);
    map[QStringLiteral("isMine")] = (item.travelerId == myTravelerId || item.travelerId == QLatin1String("all"));
    map[QStringLiteral("authorId")] = item.authorId;
    map[QStringLiteral("title")] = item.title;
    map[QStringLiteral("details")] = item.details;

    const QJsonObject data = item.data();
    map[QStringLiteral("airline")] = data.value(QStringLiteral("airline")).toString();
    map[QStringLiteral("flightNumber")] = data.value(QStringLiteral("flightNumber")).toString();
    map[QStringLiteral("departureAirport")] = data.value(QStringLiteral("departureAirport")).toString();
    map[QStringLiteral("departureTime")] = data.value(QStringLiteral("departureTime")).toString();
    map[QStringLiteral("arrivalAirport")] = data.value(QStringLiteral("arrivalAirport")).toString();
    map[QStringLiteral("arrivalTime")] = data.value(QStringLiteral("arrivalTime")).toString();
    map[QStringLiteral("confirmation")] = data.value(QStringLiteral("confirmation")).toString();
    map[QStringLiteral("seat")] = data.value(QStringLiteral("seat")).toString();

    map[QStringLiteral("hotelName")] = data.value(QStringLiteral("hotelName")).toString();
    map[QStringLiteral("address")] = data.value(QStringLiteral("address")).toString();
    map[QStringLiteral("roomType")] = data.value(QStringLiteral("roomType")).toString();
    map[QStringLiteral("notes")] = data.value(QStringLiteral("notes")).toString();

    return map;
}

} // namespace

TravelItemViewModel::TravelItemViewModel(QObject *parent)
    : TravelItemViewModel(TravelItemStore::instance(), parent)
{
}

TravelItemViewModel::TravelItemViewModel(TravelItemStore *store, QObject *parent)
    : QObject(parent)
    , m_store(nullptr)
{
    setStore(store ? store : TravelItemStore::instance());
}

void TravelItemViewModel::setStore(TravelItemStore *store)
{
    if (m_store == store)
        return;
    if (m_store)
        disconnect(m_store, nullptr, this, nullptr);
    m_store = store;
    if (m_store) {
        connect(m_store, &TravelItemStore::itemsChanged, this, [this]() {
            m_revision++;
            emit itemsUpdated();
        });
        connect(m_store, &TravelItemStore::syncStatusChanged, this, &TravelItemViewModel::isSyncingChanged);
        connect(m_store, &TravelItemStore::syncFailed, this, &TravelItemViewModel::lastSyncErrorChanged);
        connect(m_store, &TravelItemStore::lastErrorChanged, this, &TravelItemViewModel::lastSyncErrorChanged);
    }
    m_revision++;
    emit itemsUpdated();
}

TravelItemViewModel *TravelItemViewModel::create(QQmlEngine *, QJSEngine *)
{
    static TravelItemViewModel *s_instance = nullptr;
    if (!s_instance) {
        s_instance = new TravelItemViewModel();
    }
    return s_instance;
}

void TravelItemViewModel::setActiveFilter(const QString &filter)
{
    if (m_activeFilter != filter) {
        m_activeFilter = filter;
        m_revision++;
        emit activeFilterChanged();
        emit itemsUpdated();
    }
}

void TravelItemViewModel::setActiveTravelerId(const QString &travelerId)
{
    if (m_activeTravelerId != travelerId) {
        m_activeTravelerId = travelerId;
        m_revision++;
        emit activeTravelerIdChanged();
        emit itemsUpdated();
    }
}

bool TravelItemViewModel::isSyncing() const
{
    return m_store ? m_store->isSyncing() : false;
}

QString TravelItemViewModel::lastSyncError() const
{
    return m_store ? m_store->lastError() : QString();
}

QStringList TravelItemViewModel::availableTravelers() const
{
    return {QStringLiteral("kelby"), QStringLiteral("jill"), QStringLiteral("clint"), QStringLiteral("dawnell")};
}

QVariantList TravelItemViewModel::itemsForDate(const QString &date) const
{
    QVariantList list;
    if (!m_store)
        return list;

    QString currentTraveler = m_activeTravelerId;
    if (currentTraveler.isEmpty()) {
        OnboardingViewModel *onb = OnboardingViewModel::instance();
        if (onb)
            currentTraveler = onb->currentTraveler();
    }

    const QString filterTraveler = (m_activeFilter == QLatin1String("mine")) ? currentTraveler : QStringLiteral("all");
    const QVector<TravelItem> items = m_store->itemsForDate(date, filterTraveler, true);

    for (const TravelItem &item : items) {
        list.append(mapFromTravelItem(item, currentTraveler));
    }
    return list;
}

QVariantMap TravelItemViewModel::itemById(const QString &id) const
{
    if (!m_store)
        return {};
    TravelItem item = m_store->findItem(id);
    if (item.id.isEmpty())
        return {};

    QString currentTraveler = m_activeTravelerId;
    if (currentTraveler.isEmpty()) {
        OnboardingViewModel *onb = OnboardingViewModel::instance();
        if (onb)
            currentTraveler = onb->currentTraveler();
    }
    return mapFromTravelItem(item, currentTraveler);
}

void TravelItemViewModel::saveFlight(const QString &id,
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
                                     const QString &notes)
{
    if (!m_store)
        return;

    TravelItem item;
    if (!id.isEmpty()) {
        item = m_store->findItem(id);
        item.id = id;
    }

    item.itemType = QStringLiteral("flight");
    item.date = date;
    item.travelerId = travelerId.isEmpty() ? QStringLiteral("all") : travelerId;
    item.authorId = m_activeTravelerId;

    QString depText = departureAirport;
    if (!departureTime.isEmpty()) depText += QStringLiteral(" ") + departureTime;
    QString arrText = arrivalAirport;
    if (!arrivalTime.isEmpty()) arrText += QStringLiteral(" ") + arrivalTime;

    item.title = QStringLiteral("%1 %2: %3 -> %4").arg(airline, flightNumber, departureAirport, arrivalAirport);
    item.details = QStringLiteral("%1 -> %2").arg(depText, arrText);
    if (!seat.isEmpty()) item.details += QStringLiteral(" | Seat %1").arg(seat);

    QJsonObject data;
    data[QStringLiteral("airline")] = airline;
    data[QStringLiteral("flightNumber")] = flightNumber;
    data[QStringLiteral("departureAirport")] = departureAirport;
    data[QStringLiteral("departureTime")] = departureTime;
    data[QStringLiteral("arrivalAirport")] = arrivalAirport;
    data[QStringLiteral("arrivalTime")] = arrivalTime;
    data[QStringLiteral("confirmation")] = confirmation;
    data[QStringLiteral("seat")] = seat;
    data[QStringLiteral("notes")] = notes;
    item.setData(data);

    m_store->saveItem(item);
}

void TravelItemViewModel::saveHotel(const QString &id,
                                    const QString &checkInDate,
                                    const QString &checkOutDate,
                                    const QString &travelerId,
                                    const QString &hotelName,
                                    const QString &address,
                                    const QString &confirmation,
                                    const QString &roomType,
                                    const QString &notes)
{
    if (!m_store)
        return;

    TravelItem item;
    if (!id.isEmpty()) {
        item = m_store->findItem(id);
        item.id = id;
    }

    item.itemType = QStringLiteral("hotel");
    item.date = checkInDate;
    item.endDate = checkOutDate;
    item.travelerId = travelerId.isEmpty() ? QStringLiteral("all") : travelerId;
    item.authorId = m_activeTravelerId;

    item.title = hotelName;
    item.details = address;
    if (!confirmation.isEmpty()) item.details += QStringLiteral(" | Conf: %1").arg(confirmation);

    QJsonObject data;
    data[QStringLiteral("hotelName")] = hotelName;
    data[QStringLiteral("address")] = address;
    data[QStringLiteral("confirmation")] = confirmation;
    data[QStringLiteral("roomType")] = roomType;
    data[QStringLiteral("notes")] = notes;
    item.setData(data);

    m_store->saveItem(item);
}

void TravelItemViewModel::deleteItem(const QString &id)
{
    if (m_store)
        m_store->removeItem(id);
}

void TravelItemViewModel::cloneForTraveler(const QString &id, const QString &targetTravelerId, const QString &newSeat)
{
    if (!m_store)
        return;
    TravelItem src = m_store->findItem(id);
    if (src.id.isEmpty())
        return;

    TravelItem clone = src;
    clone.id.clear(); // Will generate new random ID
    clone.travelerId = targetTravelerId;
    clone.authorId = m_activeTravelerId;

    QJsonObject data = clone.data();
    if (!newSeat.isEmpty()) {
        data[QStringLiteral("seat")] = newSeat;
        clone.setData(data);

        // Update details seat display
        int seatIdx = clone.details.indexOf(QLatin1String(" | Seat "));
        if (seatIdx >= 0) {
            clone.details = clone.details.left(seatIdx) + QStringLiteral(" | Seat %1").arg(newSeat);
        } else {
            clone.details += QStringLiteral(" | Seat %1").arg(newSeat);
        }
    }

    m_store->saveItem(clone);
}

QString TravelItemViewModel::shareText(const QString &id) const
{
    if (!m_store)
        return {};
    TravelItem item = m_store->findItem(id);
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
        QString seat = data.value(QStringLiteral("seat")).toString();
        if (!seat.isEmpty()) text += QStringLiteral("Seat: %1\n").arg(seat);
        QString conf = data.value(QStringLiteral("confirmation")).toString();
        if (!conf.isEmpty()) text += QStringLiteral("Confirmation: %1\n").arg(conf);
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
        QString conf = data.value(QStringLiteral("confirmation")).toString();
        if (!conf.isEmpty()) text += QStringLiteral("Confirmation: %1\n").arg(conf);
    }

    QString notes = data.value(QStringLiteral("notes")).toString();
    if (!notes.isEmpty()) text += QStringLiteral("Notes: %1\n").arg(notes);

    return text.trimmed();
}

void TravelItemViewModel::shareItem(const QString &id)
{
    const QString text = shareText(id);
    if (text.isEmpty())
        return;

    // Always copy to clipboard
    QClipboard *cb = QGuiApplication::clipboard();
    if (cb)
        cb->setText(text);

#ifdef Q_OS_ANDROID
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (context.isValid()) {
        QJniObject sendAction = QJniObject::fromString(QStringLiteral("android.intent.action.SEND"));
        QJniObject sendIntent("android/content/Intent", "(Ljava/lang/String;)V", sendAction.object<jstring>());

        QJniObject mimeType = QJniObject::fromString(QStringLiteral("text/plain"));
        sendIntent.callObjectMethod("setType", "(Ljava/lang/String;)Landroid/content/Intent;", mimeType.object<jstring>());

        QJniObject extraText = QJniObject::fromString(QStringLiteral("android.intent.extra.TEXT"));
        QJniObject shareContent = QJniObject::fromString(text);
        sendIntent.callObjectMethod("putExtra",
                                    "(Ljava/lang/String;Ljava/lang/String;)Landroid/content/Intent;",
                                    extraText.object<jstring>(),
                                    shareContent.object<jstring>());

        QJniObject chooserTitle = QJniObject::fromString(QStringLiteral("Share Travel Details"));
        QJniObject chooser = QJniObject::callStaticObjectMethod(
            "android/content/Intent",
            "createChooser",
            "(Landroid/content/Intent;Ljava/lang/CharSequence;)Landroid/content/Intent;",
            sendIntent.object(),
            chooserTitle.object<jstring>());

        chooser.callObjectMethod("addFlags", "(I)Landroid/content/Intent;", jint(0x10000000));
        context.callMethod<void>("startActivity", "(Landroid/content/Intent;)V", chooser.object());
    }
#endif
}

void TravelItemViewModel::refresh()
{
    if (m_store)
        m_store->refreshRemote();
    m_revision++;
    emit itemsUpdated();
}
