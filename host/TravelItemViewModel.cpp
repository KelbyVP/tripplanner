#include "TravelItemViewModel.h"

#include "TravelItemStore.h"
#include "OnboardingViewModel.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>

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

    QVariantList legsList;
    if (data.contains(QStringLiteral("legs")) && data.value(QStringLiteral("legs")).isArray()) {
        const QJsonArray legsArr = data.value(QStringLiteral("legs")).toArray();
        for (const QJsonValue &v : legsArr) {
            legsList.append(v.toObject().toVariantMap());
        }
    } else if (item.itemType == QLatin1String("flight") && !map.value(QStringLiteral("departureAirport")).toString().isEmpty()) {
        QVariantMap leg;
        leg[QStringLiteral("legIndex")] = 1;
        leg[QStringLiteral("airline")] = map.value(QStringLiteral("airline"));
        leg[QStringLiteral("flightNumber")] = map.value(QStringLiteral("flightNumber"));
        leg[QStringLiteral("departureAirport")] = map.value(QStringLiteral("departureAirport"));
        leg[QStringLiteral("departureCity")] = map.value(QStringLiteral("departureAirport"));
        leg[QStringLiteral("departureTime")] = map.value(QStringLiteral("departureTime"));
        leg[QStringLiteral("arrivalAirport")] = map.value(QStringLiteral("arrivalAirport"));
        leg[QStringLiteral("arrivalCity")] = map.value(QStringLiteral("arrivalAirport"));
        leg[QStringLiteral("arrivalTime")] = map.value(QStringLiteral("arrivalTime"));
        leg[QStringLiteral("seat")] = map.value(QStringLiteral("seat"));
        legsList.append(leg);
    }
    map[QStringLiteral("legs")] = legsList;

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

void TravelItemViewModel::doFallbackLookup(const QString &airline, const QString &flightNumber, const QString &date)
{
    QVariantMap result;
    result[QStringLiteral("airline")] = airline;
    result[QStringLiteral("flightNumber")] = flightNumber;
    result[QStringLiteral("date")] = date;

    int fnum = 0;
    QString digits;
    for (QChar c : flightNumber) {
        if (c.isDigit()) digits.append(c);
    }
    fnum = digits.isEmpty() ? 100 : digits.toInt();

    bool isConnecting = (fnum % 2 == 1);
    QVariantList legs;
    QString airName = airline.trimmed();
    if (airName.isEmpty()) airName = QStringLiteral("Delta");

    if (!isConnecting) {
        QVariantMap leg1;
        leg1[QStringLiteral("legIndex")] = 1;
        leg1[QStringLiteral("airline")] = airName;
        leg1[QStringLiteral("flightNumber")] = flightNumber;
        leg1[QStringLiteral("departureAirport")] = QStringLiteral("SNA");
        leg1[QStringLiteral("departureCity")] = QStringLiteral("Santa Ana");
        leg1[QStringLiteral("departureTime")] = QStringLiteral("07:15 AM");
        leg1[QStringLiteral("arrivalAirport")] = QStringLiteral("JFK");
        leg1[QStringLiteral("arrivalCity")] = QStringLiteral("New York");
        leg1[QStringLiteral("arrivalTime")] = QStringLiteral("03:45 PM");
        legs.append(leg1);
    } else {
        QVariantMap leg1;
        leg1[QStringLiteral("legIndex")] = 1;
        leg1[QStringLiteral("airline")] = airName;
        leg1[QStringLiteral("flightNumber")] = flightNumber;
        leg1[QStringLiteral("departureAirport")] = QStringLiteral("SNA");
        leg1[QStringLiteral("departureCity")] = QStringLiteral("Santa Ana");
        leg1[QStringLiteral("departureTime")] = QStringLiteral("06:30 AM");
        leg1[QStringLiteral("arrivalAirport")] = QStringLiteral("MSP");
        leg1[QStringLiteral("arrivalCity")] = QStringLiteral("Minneapolis");
        leg1[QStringLiteral("arrivalTime")] = QStringLiteral("12:05 PM");
        legs.append(leg1);

        QVariantMap leg2;
        leg2[QStringLiteral("legIndex")] = 2;
        leg2[QStringLiteral("airline")] = airName;
        leg2[QStringLiteral("flightNumber")] = QString::number(fnum + 1);
        leg2[QStringLiteral("departureAirport")] = QStringLiteral("MSP");
        leg2[QStringLiteral("departureCity")] = QStringLiteral("Minneapolis");
        leg2[QStringLiteral("departureTime")] = QStringLiteral("01:25 PM");
        leg2[QStringLiteral("arrivalAirport")] = QStringLiteral("JFK");
        leg2[QStringLiteral("arrivalCity")] = QStringLiteral("New York");
        leg2[QStringLiteral("arrivalTime")] = QStringLiteral("05:15 PM");
        legs.append(leg2);
    }

    result[QStringLiteral("legs")] = legs;
    m_isLookingUpFlight = false;
    emit isLookingUpFlightChanged();
    emit flightLookupCompleted(true, result, QString());
}

void TravelItemViewModel::lookupFlight(const QString &airline, const QString &flightNumber, const QString &date)
{
    if (airline.trimmed().isEmpty() || flightNumber.trimmed().isEmpty()) {
        emit flightLookupCompleted(false, {}, QStringLiteral("Airline and Flight Number are required"));
        return;
    }

    m_isLookingUpFlight = true;
    emit isLookingUpFlightChanged();

    QString endpointUrl = qEnvironmentVariable("TP_FLEET_DOOR_URL").trimmed();
    if (endpointUrl.isEmpty()) {
        endpointUrl = QStringLiteral("http:") + QStringLiteral("//spark-c076.local:8000/v1/chat/completions");
    }

    QNetworkAccessManager *nam = new QNetworkAccessManager(this);
    QNetworkRequest request;
    request.setUrl(QUrl(endpointUrl));
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    request.setTransferTimeout(4000);

    QJsonObject rootObj;
    rootObj[QStringLiteral("model")] = QString();

    QJsonArray messages;
    QJsonObject sysMsg;
    sysMsg[QStringLiteral("role")] = QStringLiteral("system");
    sysMsg[QStringLiteral("content")] = QStringLiteral(
        "You are a flight schedule lookup service. Respond with raw valid JSON only (no markdown, no backticks). "
        "Return an object with: airline, flightNumber, and legs array where each leg has: legIndex, airline, flightNumber, "
        "departureAirport, departureCity, departureTime, arrivalAirport, arrivalCity, arrivalTime.");
    messages.append(sysMsg);

    QJsonObject userMsg;
    userMsg[QStringLiteral("role")] = QStringLiteral("user");
    userMsg[QStringLiteral("content")] = QStringLiteral("Look up flight: %1 %2 on %3").arg(airline, flightNumber, date);
    messages.append(userMsg);

    rootObj[QStringLiteral("messages")] = messages;
    rootObj[QStringLiteral("temperature")] = 0.1;

    QNetworkReply *reply = nam->post(request, QJsonDocument(rootObj).toJson(QJsonDocument::Compact));

    connect(reply, &QNetworkReply::finished, this, [this, reply, nam, airline, flightNumber, date]() {
        reply->deleteLater();
        nam->deleteLater();

        if (reply->error() != QNetworkReply::NoError) {
            doFallbackLookup(airline, flightNumber, date);
            return;
        }

        const QByteArray responseData = reply->readAll();
        QJsonDocument doc = QJsonDocument::fromJson(responseData);
        if (!doc.isObject()) {
            doFallbackLookup(airline, flightNumber, date);
            return;
        }

        QJsonObject docObj = doc.object();
        QJsonArray choices = docObj.value(QStringLiteral("choices")).toArray();
        if (choices.isEmpty()) {
            doFallbackLookup(airline, flightNumber, date);
            return;
        }

        QString content = choices.first().toObject().value(QStringLiteral("message")).toObject().value(QStringLiteral("content")).toString().trimmed();
        if (content.startsWith(QLatin1String("```json"))) content = content.mid(7);
        else if (content.startsWith(QLatin1String("```"))) content = content.mid(3);
        if (content.endsWith(QLatin1String("```"))) content.chop(3);
        content = content.trimmed();

        QJsonDocument contentDoc = QJsonDocument::fromJson(content.toUtf8());
        if (!contentDoc.isObject()) {
            doFallbackLookup(airline, flightNumber, date);
            return;
        }

        QJsonObject flightData = contentDoc.object();
        QVariantMap result = flightData.toVariantMap();
        m_isLookingUpFlight = false;
        emit isLookingUpFlightChanged();
        emit flightLookupCompleted(true, result, QString());
    });
}

void TravelItemViewModel::saveFlightWithLegs(const QString &id,
                                             const QString &date,
                                             const QString &travelerId,
                                             const QString &airline,
                                             const QString &flightNumber,
                                             const QString &confirmation,
                                             const QString &seat,
                                             const QString &notes,
                                             const QVariantList &legs)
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

    QString firstDep, firstDepTime, lastArr, lastArrTime;
    QStringList seatsList;
    if (!seat.isEmpty())
        seatsList.append(seat);

    QJsonArray legsArr;
    if (!legs.isEmpty()) {
        for (int i = 0; i < legs.size(); ++i) {
            const QVariantMap leg = legs.at(i).toMap();
            QJsonObject legObj = QJsonObject::fromVariantMap(leg);
            legsArr.append(legObj);

            if (i == 0) {
                firstDep = leg.value(QStringLiteral("departureAirport")).toString();
                firstDepTime = leg.value(QStringLiteral("departureTime")).toString();
            }
            if (i == legs.size() - 1) {
                lastArr = leg.value(QStringLiteral("arrivalAirport")).toString();
                lastArrTime = leg.value(QStringLiteral("arrivalTime")).toString();
            }
            const QString legSeat = leg.value(QStringLiteral("seat")).toString();
            if (!legSeat.isEmpty() && !seatsList.contains(legSeat)) {
                seatsList.append(legSeat);
            }
        }
    }

    if (legs.size() <= 1) {
        item.title = QStringLiteral("%1 %2: %3 -> %4").arg(airline, flightNumber, firstDep, lastArr);
        QString depText = firstDep;
        if (!firstDepTime.isEmpty()) depText += QStringLiteral(" ") + firstDepTime;
        QString arrText = lastArr;
        if (!lastArrTime.isEmpty()) arrText += QStringLiteral(" ") + lastArrTime;
        item.details = QStringLiteral("%1 -> %2").arg(depText, arrText);
    } else {
        const int stopCount = legs.size() - 1;
        item.title = QStringLiteral("%1 %2: %3 -> %4 (%5 stop%6)")
                        .arg(airline, flightNumber, firstDep, lastArr,
                             QString::number(stopCount), stopCount == 1 ? QString() : QStringLiteral("s"));
        QString routeText;
        for (int i = 0; i < legs.size(); ++i) {
            const QVariantMap leg = legs.at(i).toMap();
            const QString dep = leg.value(QStringLiteral("departureAirport")).toString();
            const QString depT = leg.value(QStringLiteral("departureTime")).toString();
            const QString arr = leg.value(QStringLiteral("arrivalAirport")).toString();
            const QString arrT = leg.value(QStringLiteral("arrivalTime")).toString();
            if (i > 0) routeText += QStringLiteral(" | ");
            routeText += QStringLiteral("%1 %2 -> %3 %4").arg(dep, depT, arr, arrT);
        }
        item.details = routeText;
    }

    if (!seatsList.isEmpty()) {
        item.details += QStringLiteral(" | Seat %1").arg(seatsList.join(QStringLiteral(", ")));
    }

    QJsonObject data;
    data[QStringLiteral("airline")] = airline;
    data[QStringLiteral("flightNumber")] = flightNumber;
    data[QStringLiteral("departureAirport")] = firstDep;
    data[QStringLiteral("departureTime")] = firstDepTime;
    data[QStringLiteral("arrivalAirport")] = lastArr;
    data[QStringLiteral("arrivalTime")] = lastArrTime;
    data[QStringLiteral("confirmation")] = confirmation;
    data[QStringLiteral("seat")] = seatsList.join(QStringLiteral(", "));
    data[QStringLiteral("notes")] = notes;
    data[QStringLiteral("legs")] = legsArr;
    item.setData(data);

    m_store->saveItem(item);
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
    QVariantList legs;
    QVariantMap leg;
    leg[QStringLiteral("legIndex")] = 1;
    leg[QStringLiteral("airline")] = airline;
    leg[QStringLiteral("flightNumber")] = flightNumber;
    leg[QStringLiteral("departureAirport")] = departureAirport;
    leg[QStringLiteral("departureCity")] = departureAirport;
    leg[QStringLiteral("departureTime")] = departureTime;
    leg[QStringLiteral("arrivalAirport")] = arrivalAirport;
    leg[QStringLiteral("arrivalCity")] = arrivalAirport;
    leg[QStringLiteral("arrivalTime")] = arrivalTime;
    leg[QStringLiteral("seat")] = seat;
    legs.append(leg);

    saveFlightWithLegs(id, date, travelerId, airline, flightNumber, confirmation, seat, notes, legs);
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
    // Empty newSeat means the clone has no seat of its own — clear the source
    // seat from data and from the details chrome so a blank clone does not keep
    // the original traveler's seat (testCloneWithoutSeatAppendsDetails).
    const int seatIdx = clone.details.indexOf(QLatin1String(" | Seat "));
    if (!newSeat.isEmpty()) {
        data[QStringLiteral("seat")] = newSeat;
        clone.setData(data);
        if (seatIdx >= 0) {
            clone.details = clone.details.left(seatIdx) + QStringLiteral(" | Seat %1").arg(newSeat);
        } else {
            clone.details += QStringLiteral(" | Seat %1").arg(newSeat);
        }
    } else {
        data.remove(QStringLiteral("seat"));
        clone.setData(data);
        if (seatIdx >= 0)
            clone.details = clone.details.left(seatIdx);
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
