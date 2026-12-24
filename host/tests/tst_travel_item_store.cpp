#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QClipboard>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QHostAddress>
#include <QDateTime>
#include <QTime>
#include <QTimeZone>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QSettings>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QDate>
#include <QTemporaryDir>
#include <QUrl>
#include <QUrlQuery>

#include "AssetChannel.h"
#include "DayIdentityCache.h"
#include "DayIdentityDescriptor.h"
#include "conflict/ContestedSheetModel.h"
#include "fake/FakeArtworkTransport.h"
#include "OnboardingViewModel.h"

#include "../TravelItemStore.h"
#include "../TravelItemViewModel.h"

namespace {

QString base64Url(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toBase64(QByteArray::Base64UrlEncoding
                                              | QByteArray::OmitTrailingEquals));
}

QString tokenExpiringAt(const QDateTime &when)
{
    QJsonObject payload;
    payload.insert(QStringLiteral("exp"), double(when.toSecsSinceEpoch()));
    payload.insert(QStringLiteral("id"), QStringLiteral("u1"));
    return base64Url(QByteArrayLiteral("{\"alg\":\"HS256\"}")) + QStringLiteral(".")
           + base64Url(QJsonDocument(payload).toJson(QJsonDocument::Compact))
           + QStringLiteral(".sig");
}

struct LocalHttpServer
{
    QTcpServer server;
    QHash<QString, QPair<int, QByteArray>> scripts;
    QStringList methodsSeen;
    QList<QByteArray> rawRequests;
    QHash<QTcpSocket *, QByteArray> pending;

    bool start()
    {
        QObject::connect(&server, &QTcpServer::newConnection, [this]() {
            QTcpSocket *sock = server.nextPendingConnection();
            QObject::connect(sock, &QTcpSocket::readyRead, [this, sock]() {
                if (sock->property("tpDone").toBool())
                    return;
                pending[sock] += sock->readAll();
                const QByteArray buf = pending.value(sock);
                const int hdrEnd = buf.indexOf("\r\n\r\n");
                if (hdrEnd < 0)
                    return;
                int contentLength = 0;
                const QString header = QString::fromLatin1(buf.left(hdrEnd));
                const QStringList lines = header.split(QStringLiteral("\r\n"));
                for (const QString &headerLine : lines) {
                    if (headerLine.startsWith(QStringLiteral("Content-Length:"), Qt::CaseInsensitive))
                        contentLength = headerLine.mid(QStringLiteral("Content-Length:").size()).trimmed().toInt();
                }
                if (buf.size() < hdrEnd + 4 + contentLength)
                    return;
                sock->setProperty("tpDone", true);
                const QByteArray req = buf.left(hdrEnd + 4 + contentLength);
                rawRequests.append(req);
                const QString line = lines.value(0);
                const int space = line.indexOf(QLatin1Char(' '));
                const QString method = line.left(space);
                const int pathStart = space + 1;
                const int pathEnd = line.indexOf(QLatin1Char(' '), pathStart);
                QString path = line.mid(pathStart, pathEnd - pathStart);
                const int qm = path.indexOf(QLatin1Char('?'));
                if (qm >= 0)
                    path = path.left(qm);
                methodsSeen.append(method + QLatin1Char(' ') + path);
                const auto hit = scripts.value(method + QLatin1Char(' ') + path);
                const int status = hit.first ? hit.first : 404;
                const QByteArray body = hit.second;
                const QByteArray resp = QByteArrayLiteral("HTTP/1.1 ")
                    + QByteArray::number(status) + QByteArrayLiteral(" OK\r\n")
                    + QByteArrayLiteral("Content-Length: ") + QByteArray::number(body.size())
                    + QByteArrayLiteral("\r\nConnection: close\r\n\r\n") + body;
                sock->write(resp);
                sock->disconnectFromHost();
                pending.remove(sock);
            });
            QObject::connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
        });
        return server.listen(QHostAddress::LocalHost, 0);
    }

    QUrl baseUrl() const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1/api/collections/trip_items/records")
                        .arg(server.serverPort()));
    }

    void script(const QString &method, const QString &path, int status, const QByteArray &body)
    {
        scripts.insert(method + QLatin1Char(' ') + path, qMakePair(status, body));
    }
};

// Airport codes the old fallback invented. A failed lookup must not return them.
bool resultContainsFabricatedRoute(const QVariant &result)
{
    const QByteArray blob = QJsonDocument::fromVariant(result).toJson(QJsonDocument::Compact);
    return blob.contains("SNA") || blob.contains("JFK") || blob.contains("MSP")
           || blob.contains("Santa Ana") || blob.contains("Minneapolis");
}

struct SettingsOrgGuard
{
    QString org = QCoreApplication::organizationName();
    QString app = QCoreApplication::applicationName();
    ~SettingsOrgGuard()
    {
        QSettings().clear();
        QCoreApplication::setOrganizationName(org);
        QCoreApplication::setApplicationName(app);
    }
};

} // namespace

class TstTravelItemStore : public QObject
{
    Q_OBJECT

private slots:
    void testActiveTripIsolationFiltersItemsAcrossTrips();
    void init()
    {
        qunsetenv("TP_TRAVEL_SYNC_URL");
        qunsetenv("TP_URL");
        qunsetenv("TP_ARTWORK_PASSWORD");
        qunsetenv("TP_ARTWORK_EMAIL");
        qunsetenv("TP_SCOPE_ID");
        qunsetenv("TP_TRIP_ID");
        qunsetenv("TP_FLEET_DOOR_URL");
        TravelItemStore store;
        store.clear();
    }

    void testLocalSaveAndLoad();
    void testFilteringByDateAndTraveler();
    void testCloneForTraveler();
    void testCloneToAllTravelers();
    void testSaveAndFindHotelWithConfirmation();
    void testRevisionAndFilterReactivity();
    void testShareTextFormatting();
    void testSaveAndLoadFlightWithLegs();
    void testFlightLookup();
    void testViewModelCreateAndStoreSwap();
    void testItemsForDateMineFilter();
    void testLookupRejectsBlankInput();
    void testLookupConnectingFallback();
    void testShareItemCopiesClipboard();
    void testItemByIdEmpty();
    void testAvailableTravelersAndActiveTraveler();
    void testTravelItemJsonRoundTrip();
    void testHotelDateRangeFilter();
    void testStorePersistenceRoundTrip();
    void testRemoteSyncMergesItems();
    void testUpdateExistingItemUsesPatch();
    void testRemoveItemDeletesRemote();
    void testFlightLookupHttpSuccess();
    void testFlightLookupDirectFallback();
    void testDisplayNamesAndLegsMapping();
    void testCloneWithoutSeatAppendsDetails();
    void testShareTextMinimalFlight();
    void testSyncStatusSignals();
    void testMultiStopPluralTitle();
    void testRemoteSyncRejectsInvalidJson();
    void testNewItemPostsToRemote();
    void testFlightLookupMarkdownJson();
    void testShareItemEmptyIsNoOp();
    void testShareTextIncludesNotes();
    void testFlightLookupFallsBackOnBadHttpBody();
    void testBareFlightMapsOneLeg();
    void testNullStoreAndRepeatSetStore();
    void testLookupEmptyChoicesAndNonObjectContent();
    void testCloneMissingIdAndAppendsSeat();
    void testStoreLoadSaveEdgesAndRemoteMerge();
    void remoteWriteSendsBearerTripAndScope();
    void remoteCreatePostsConfiguredTripId();
    void remoteCreateSendsIdentityScope();
    void remoteCreateWithoutScopeDoesNotPost();
    void testFailedLookupDoesNotFabricateRoute();
    void testDisplayNameDoesNotMatchTravelerId();
    void saveItemStampsTheInjectedClock();
    void refreshKeepsANewerLocalRowAndNamesAnHttpError();
    void refreshKeepsDirtyLocalBookingWhenRemoteIsNewer();
    void identityScopeFallsThroughTheDayThenTheLiveDayThenAnyScope();
    void testOfflineCreateEditedBeforeAckRetriesPostNeverPatch();
    void testOfflineDeleteTombstoneFlushesOnRefreshAndRemoteDeletePrunesAcked();
    void testPerUserScopeIdIsolatesLocalStorageFiles();
    void remoteDeleteHoldsDirtyAckedBookingInContestedSheet();
    void newBookingOnColdDayCacheUsesOpenTripScope();
};

void TstTravelItemStore::saveItemStampsTheInjectedClock()
{
    const QDateTime utc(QDate(2026, 9, 28), QTime(14, 5), QTimeZone::UTC);
    TravelItemStore store;
    FixedClock clock(utc);
    store.setClock(clock);
    TravelItem item;
    item.id = QStringLiteral("clockstamp000001");
    item.date = QStringLiteral("2026-09-28");
    store.saveItem(item);
    QCOMPARE(store.findItem(item.id).updated, utc);
}

void TstTravelItemStore::testLocalSaveAndLoad()
{
    TravelItem item;
    item.id = QStringLiteral("test12345678901");
    item.tripId = QStringLiteral("escape-2026");
    item.itemType = QStringLiteral("flight");
    item.date = QStringLiteral("2026-09-23");
    item.travelerId = QStringLiteral("kelby");
    item.title = QStringLiteral("Delta 1422: SNA -> JFK");
    item.details = QStringLiteral("SNA 07:15 AM -> JFK 03:45 PM | Seat 23A");

    QJsonObject data;
    data[QStringLiteral("airline")] = QStringLiteral("Delta");
    data[QStringLiteral("flightNumber")] = QStringLiteral("1422");
    data[QStringLiteral("departureAirport")] = QStringLiteral("SNA");
    data[QStringLiteral("seat")] = QStringLiteral("23A");
    item.setData(data);

    TravelItemStore store;
    store.saveItem(item);

    TravelItem retrieved = store.findItem(QStringLiteral("test12345678901"));
    QCOMPARE(retrieved.id, QStringLiteral("test12345678901"));
    QCOMPARE(retrieved.travelerId, QStringLiteral("kelby"));
    QCOMPARE(retrieved.data().value(QStringLiteral("seat")).toString(), QStringLiteral("23A"));
}

void TstTravelItemStore::testFilteringByDateAndTraveler()
{
    TravelItemStore store;

    TravelItem f1;
    f1.id = QStringLiteral("item_kelby");
    f1.date = QStringLiteral("2026-09-23");
    f1.travelerId = QStringLiteral("kelby");
    store.saveItem(f1);

    TravelItem f2;
    f2.id = QStringLiteral("item_clint");
    f2.date = QStringLiteral("2026-09-23");
    f2.travelerId = QStringLiteral("clint");
    store.saveItem(f2);

    TravelItem f3;
    f3.id = QStringLiteral("item_all");
    f3.date = QStringLiteral("2026-09-23");
    f3.travelerId = QStringLiteral("all");
    store.saveItem(f3);

    // Kelby query includes kelby + all
    QVector<TravelItem> kelbyItems = store.itemsForDate(QStringLiteral("2026-09-23"), QStringLiteral("kelby"), true);
    QCOMPARE(kelbyItems.size(), 2);

    // All query includes everything on that date
    QVector<TravelItem> allItems = store.itemsForDate(QStringLiteral("2026-09-23"), QStringLiteral("all"), true);
    QCOMPARE(allItems.size(), 3);
}

void TstTravelItemStore::testCloneForTraveler()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);

    vm.saveFlight(QStringLiteral("orig_flight"),
                  QStringLiteral("2026-09-23"),
                  QStringLiteral("jill"),
                  QStringLiteral("Delta"),
                  QStringLiteral("1422"),
                  QStringLiteral("SNA"),
                  QStringLiteral("07:15 AM"),
                  QStringLiteral("JFK"),
                  QStringLiteral("03:45 PM"),
                  QStringLiteral("CONF123"),
                  QStringLiteral("23B"),
                  QStringLiteral("Window seat"));

    // Jill clones for Kelby with seat 23A
    vm.cloneForTraveler(QStringLiteral("orig_flight"), QStringLiteral("kelby"), QStringLiteral("23A"));

    QVector<TravelItem> kelbyItems = store.itemsForDate(QStringLiteral("2026-09-23"), QStringLiteral("kelby"), false);
    QCOMPARE(kelbyItems.size(), 1);
    QCOMPARE(kelbyItems.first().travelerId, QStringLiteral("kelby"));
    QCOMPARE(kelbyItems.first().data().value(QStringLiteral("seat")).toString(), QStringLiteral("23A"));
}

void TstTravelItemStore::testCloneToAllTravelers()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);

    vm.saveFlight(QStringLiteral("master_flight"),
                  QStringLiteral("2026-09-23"),
                  QStringLiteral("kelby"),
                  QStringLiteral("Delta"),
                  QStringLiteral("1422"),
                  QStringLiteral("SNA"),
                  QStringLiteral("07:15 AM"),
                  QStringLiteral("JFK"),
                  QStringLiteral("03:45 PM"),
                  QStringLiteral("CONF999"),
                  QStringLiteral("23A"),
                  QStringLiteral(""));

    // Clone to Jill
    vm.cloneForTraveler(QStringLiteral("master_flight"), QStringLiteral("jill"), QStringLiteral("23B"));
    // Clone to Clint
    vm.cloneForTraveler(QStringLiteral("master_flight"), QStringLiteral("clint"), QStringLiteral("24A"));
    // Clone to Dawnell
    vm.cloneForTraveler(QStringLiteral("master_flight"), QStringLiteral("dawnell"), QStringLiteral("24B"));

    QVector<TravelItem> jillItems = store.itemsForDate(QStringLiteral("2026-09-23"), QStringLiteral("jill"), false);
    QCOMPARE(jillItems.size(), 1);
    QCOMPARE(jillItems.first().data().value(QStringLiteral("seat")).toString(), QStringLiteral("23B"));

    QVector<TravelItem> clintItems = store.itemsForDate(QStringLiteral("2026-09-23"), QStringLiteral("clint"), false);
    QCOMPARE(clintItems.size(), 1);
    QCOMPARE(clintItems.first().data().value(QStringLiteral("seat")).toString(), QStringLiteral("24A"));

    QVector<TravelItem> dawnellItems = store.itemsForDate(QStringLiteral("2026-09-23"), QStringLiteral("dawnell"), false);
    QCOMPARE(dawnellItems.size(), 1);
    QCOMPARE(dawnellItems.first().data().value(QStringLiteral("seat")).toString(), QStringLiteral("24B"));
}

void TstTravelItemStore::testSaveAndFindHotelWithConfirmation()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);

    vm.saveHotel(QStringLiteral("hotel_nyc"),
                 QStringLiteral("2026-09-23"),
                 QStringLiteral("2026-09-26"),
                 QStringLiteral("all"),
                 QStringLiteral("Marriott Marquis"),
                 QStringLiteral("1535 Broadway, New York, NY"),
                 QStringLiteral("MAR-8877"),
                 QStringLiteral("King Bed"),
                 QStringLiteral("Times Square view"));

    TravelItem item = store.findItem(QStringLiteral("hotel_nyc"));
    QCOMPARE(item.id, QStringLiteral("hotel_nyc"));
    QCOMPARE(item.itemType, QStringLiteral("hotel"));
    QCOMPARE(item.date, QStringLiteral("2026-09-23"));
    QCOMPARE(item.endDate, QStringLiteral("2026-09-26"));
    QCOMPARE(item.data().value(QStringLiteral("confirmation")).toString(), QStringLiteral("MAR-8877"));

    QString text = vm.shareText(QStringLiteral("hotel_nyc"));
    QVERIFY(text.contains(QStringLiteral("Marriott Marquis")));
    QVERIFY(text.contains(QStringLiteral("1535 Broadway")));
    QVERIFY(text.contains(QStringLiteral("Confirmation: MAR-8877")));
}

void TstTravelItemStore::testRevisionAndFilterReactivity()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);

    int startRev = vm.revision();

    // Saving flight increments revision
    vm.saveFlight(QStringLiteral("flight_rev"),
                  QStringLiteral("2026-09-23"),
                  QStringLiteral("kelby"),
                  QStringLiteral("Delta"),
                  QStringLiteral("100"),
                  QStringLiteral("SNA"),
                  QStringLiteral("08:00 AM"),
                  QStringLiteral("JFK"),
                  QStringLiteral("04:00 PM"),
                  QStringLiteral("ABC"),
                  QStringLiteral("1A"),
                  QStringLiteral(""));
    QVERIFY(vm.revision() > startRev);

    // Changing filter increments revision
    int revAfterSave = vm.revision();
    vm.setActiveFilter(QStringLiteral("all"));
    QCOMPARE(vm.activeFilter(), QStringLiteral("all"));
    QVERIFY(vm.revision() > revAfterSave);

    // Cloning increments revision
    int revAfterFilter = vm.revision();
    vm.cloneForTraveler(QStringLiteral("flight_rev"), QStringLiteral("jill"), QStringLiteral("1B"));
    QVERIFY(vm.revision() > revAfterFilter);

    // Deleting increments revision
    int revAfterClone = vm.revision();
    vm.deleteItem(QStringLiteral("flight_rev"));
    QVERIFY(vm.revision() > revAfterClone);

    // Refresh increments revision
    int revAfterDelete = vm.revision();
    vm.refresh();
    QVERIFY(vm.revision() > revAfterDelete);
}

void TstTravelItemStore::testShareTextFormatting()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);
    vm.saveFlight(QStringLiteral("share_test"),
                  QStringLiteral("2026-09-23"),
                  QStringLiteral("kelby"),
                  QStringLiteral("Delta"),
                  QStringLiteral("1422"),
                  QStringLiteral("SNA"),
                  QStringLiteral("07:15 AM"),
                  QStringLiteral("JFK"),
                  QStringLiteral("03:45 PM"),
                  QStringLiteral("CONF999"),
                  QStringLiteral("23A"),
                  QStringLiteral("Carry-on only"));

    QString text = vm.shareText(QStringLiteral("share_test"));
    QVERIFY(text.contains(QStringLiteral("Delta 1422")));
    QVERIFY(text.contains(QStringLiteral("Kelby")));
    QVERIFY(text.contains(QStringLiteral("SNA")));
    QVERIFY(text.contains(QStringLiteral("JFK")));
    QVERIFY(text.contains(QStringLiteral("Seat: 23A")));
    QVERIFY(text.contains(QStringLiteral("CONF999")));
}

void TstTravelItemStore::testSaveAndLoadFlightWithLegs()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);

    QVariantList legs;
    QVariantMap leg1;
    leg1[QStringLiteral("legIndex")] = 1;
    leg1[QStringLiteral("airline")] = QStringLiteral("Delta");
    leg1[QStringLiteral("flightNumber")] = QStringLiteral("1422");
    leg1[QStringLiteral("departureAirport")] = QStringLiteral("SNA");
    leg1[QStringLiteral("departureCity")] = QStringLiteral("Santa Ana");
    leg1[QStringLiteral("departureTime")] = QStringLiteral("06:30 AM");
    leg1[QStringLiteral("arrivalAirport")] = QStringLiteral("MSP");
    leg1[QStringLiteral("arrivalCity")] = QStringLiteral("Minneapolis");
    leg1[QStringLiteral("arrivalTime")] = QStringLiteral("12:05 PM");
    leg1[QStringLiteral("seat")] = QStringLiteral("14A");
    legs.append(leg1);

    QVariantMap leg2;
    leg2[QStringLiteral("legIndex")] = 2;
    leg2[QStringLiteral("airline")] = QStringLiteral("Delta");
    leg2[QStringLiteral("flightNumber")] = QStringLiteral("884");
    leg2[QStringLiteral("departureAirport")] = QStringLiteral("MSP");
    leg2[QStringLiteral("departureCity")] = QStringLiteral("Minneapolis");
    leg2[QStringLiteral("departureTime")] = QStringLiteral("01:25 PM");
    leg2[QStringLiteral("arrivalAirport")] = QStringLiteral("JFK");
    leg2[QStringLiteral("arrivalCity")] = QStringLiteral("New York");
    leg2[QStringLiteral("arrivalTime")] = QStringLiteral("05:15 PM");
    leg2[QStringLiteral("seat")] = QStringLiteral("18C");
    legs.append(leg2);

    vm.saveFlightWithLegs(QStringLiteral("multi_leg_flight"),
                          QStringLiteral("2026-09-23"),
                          QStringLiteral("kelby"),
                          QStringLiteral("Delta"),
                          QStringLiteral("1422"),
                          QStringLiteral("CONF777"),
                          QStringLiteral("14A"),
                          QStringLiteral("Connecting flight"),
                          legs);

    QVariantMap item = vm.itemById(QStringLiteral("multi_leg_flight"));
    QCOMPARE(item.value(QStringLiteral("id")).toString(), QStringLiteral("multi_leg_flight"));
    QCOMPARE(item.value(QStringLiteral("airline")).toString(), QStringLiteral("Delta"));
    QCOMPARE(item.value(QStringLiteral("departureAirport")).toString(), QStringLiteral("SNA"));
    QCOMPARE(item.value(QStringLiteral("arrivalAirport")).toString(), QStringLiteral("JFK"));

    QString title = item.value(QStringLiteral("title")).toString();
    QVERIFY(title.contains(QStringLiteral("1 stop")));
    QVERIFY(title.contains(QStringLiteral("SNA -> JFK")));

    QString details = item.value(QStringLiteral("details")).toString();
    QVERIFY(details.contains(QStringLiteral("SNA 06:30 AM -> MSP 12:05 PM")));
    QVERIFY(details.contains(QStringLiteral("MSP 01:25 PM -> JFK 05:15 PM")));

    QVariantList retrievedLegs = item.value(QStringLiteral("legs")).toList();
    QCOMPARE(retrievedLegs.size(), 2);
    QCOMPARE(retrievedLegs[0].toMap().value(QStringLiteral("departureAirport")).toString(), QStringLiteral("SNA"));
    QCOMPARE(retrievedLegs[0].toMap().value(QStringLiteral("arrivalAirport")).toString(), QStringLiteral("MSP"));
    QCOMPARE(retrievedLegs[1].toMap().value(QStringLiteral("departureAirport")).toString(), QStringLiteral("MSP"));
    QCOMPARE(retrievedLegs[1].toMap().value(QStringLiteral("arrivalAirport")).toString(), QStringLiteral("JFK"));
}

void TstTravelItemStore::testFlightLookup()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);

    QSignalSpy spy(&vm, &TravelItemViewModel::flightLookupCompleted);
    vm.lookupFlight(QStringLiteral("Delta"), QStringLiteral("1422"), QStringLiteral("2026-09-23"));

    // No door URL finishes in this call and does not dial a host.
    QCOMPARE(spy.count(), 1);
    QVERIFY(!spy.at(0).at(0).toBool());
    QCOMPARE(spy.at(0).at(2).toString(), QStringLiteral("Flight lookup is offline."));
    QVERIFY(!resultContainsFabricatedRoute(spy.at(0).at(1)));
    QVERIFY(!vm.isLookingUpFlight());
}

void TstTravelItemStore::testViewModelCreateAndStoreSwap()
{
    TravelItemViewModel *a = TravelItemViewModel::create(nullptr, nullptr);
    TravelItemViewModel *b = TravelItemViewModel::create(nullptr, nullptr);
    QCOMPARE(a, b);

    TravelItemStore alt;
    alt.clear();
    const int before = a->revision();
    a->setStore(&alt);
    QVERIFY(a->revision() > before);
}

void TstTravelItemStore::testItemsForDateMineFilter()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);
    vm.setActiveTravelerId(QStringLiteral("kelby"));
    vm.setActiveFilter(QStringLiteral("mine"));

    vm.saveFlight(QStringLiteral("mine_only"),
                  QStringLiteral("2026-09-23"),
                  QStringLiteral("kelby"),
                  QStringLiteral("Delta"),
                  QStringLiteral("100"),
                  QStringLiteral("SNA"),
                  QStringLiteral("08:00 AM"),
                  QStringLiteral("JFK"),
                  QStringLiteral("04:00 PM"),
                  QStringLiteral("ABC"),
                  QStringLiteral("1A"),
                  QStringLiteral(""));

    vm.saveFlight(QStringLiteral("jill_only"),
                  QStringLiteral("2026-09-23"),
                  QStringLiteral("jill"),
                  QStringLiteral("Delta"),
                  QStringLiteral("101"),
                  QStringLiteral("SNA"),
                  QStringLiteral("09:00 AM"),
                  QStringLiteral("JFK"),
                  QStringLiteral("05:00 PM"),
                  QStringLiteral("DEF"),
                  QStringLiteral("2A"),
                  QStringLiteral(""));

    const QVariantList kelbyRows = vm.itemsForDate(QStringLiteral("2026-09-23"));
    QCOMPARE(kelbyRows.size(), 1);
    QCOMPARE(kelbyRows.first().toMap().value(QStringLiteral("travelerId")).toString(),
             QStringLiteral("kelby"));
    QVERIFY(kelbyRows.first().toMap().value(QStringLiteral("isMine")).toBool());

    vm.setActiveFilter(QStringLiteral("all"));
    QCOMPARE(vm.itemsForDate(QStringLiteral("2026-09-23")).size(), 2);
}

void TstTravelItemStore::testLookupRejectsBlankInput()
{
    TravelItemViewModel vm(static_cast<QObject *>(nullptr));
    QSignalSpy spy(&vm, &TravelItemViewModel::flightLookupCompleted);
    vm.lookupFlight(QStringLiteral(" "), QStringLiteral("1422"));
    QCOMPARE(spy.count(), 1);
    QVERIFY(!spy.at(0).at(0).toBool());
    QCOMPARE(spy.at(0).at(2).toString(), QStringLiteral("Airline and Flight Number are required"));
}

void TstTravelItemStore::testLookupConnectingFallback()
{
    qputenv("TP_FLEET_DOOR_URL", "http://127.0.0.1:1/v1/chat/completions");

    TravelItemViewModel vm(static_cast<QObject *>(nullptr));
    QSignalSpy spy(&vm, &TravelItemViewModel::flightLookupCompleted);
    vm.lookupFlight(QStringLiteral("Delta"), QStringLiteral("1423"), QStringLiteral("2026-09-23"));
    QVERIFY(spy.wait(5000));
    QVERIFY(!spy.at(0).at(0).toBool());
    QVERIFY(!spy.at(0).at(2).toString().trimmed().isEmpty());
    QVERIFY(!resultContainsFabricatedRoute(spy.at(0).at(1)));
    QVERIFY(!vm.isLookingUpFlight());
    qunsetenv("TP_FLEET_DOOR_URL");
}

void TstTravelItemStore::testShareItemCopiesClipboard()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);
    vm.saveHotel(QStringLiteral("clip_hotel"),
                 QStringLiteral("2026-09-23"),
                 QStringLiteral("2026-09-26"),
                 QStringLiteral("kelby"),
                 QStringLiteral("Harbor Inn"),
                 QStringLiteral("1 Pier"),
                 QStringLiteral("H-1"),
                 QStringLiteral("Queen"),
                 QStringLiteral(""));

    const QString text = vm.shareText(QStringLiteral("clip_hotel"));
    QVERIFY(text.contains(QStringLiteral("Harbor Inn")));
    vm.shareItem(QStringLiteral("clip_hotel"));
    QClipboard *cb = QGuiApplication::clipboard();
    if (cb)
        QVERIFY(cb->text().contains(QStringLiteral("Harbor Inn")));
}

void TstTravelItemStore::testItemByIdEmpty()
{
    TravelItemViewModel vm(static_cast<QObject *>(nullptr));
    QVERIFY(vm.itemById(QStringLiteral("missing")).isEmpty());
}

void TstTravelItemStore::testAvailableTravelersAndActiveTraveler()
{
    TravelItemViewModel vm(static_cast<QObject *>(nullptr));
    QCOMPARE(vm.availableTravelers().size(), 4);
    vm.setActiveTravelerId(QStringLiteral("jill"));
    QCOMPARE(vm.activeTravelerId(), QStringLiteral("jill"));
}

void TstTravelItemStore::testTravelItemJsonRoundTrip()
{
    TravelItem item;
    item.id = QStringLiteral("json-round");
    item.tripId = QStringLiteral("escape-2026");
    item.itemType = QStringLiteral("hotel");
    item.date = QStringLiteral("2026-09-23");
    item.endDate = QStringLiteral("2026-09-26");
    item.travelerId = QStringLiteral("jill");
    item.authorId = QStringLiteral("kelby");
    item.title = QStringLiteral("Inn");
    item.details = QStringLiteral("Main St");
    item.updated = QDateTime::fromString(QStringLiteral("2026-09-01T12:00:00.000Z"), Qt::ISODateWithMs);
    QJsonObject data;
    data.insert(QStringLiteral("confirmation"), QStringLiteral("ABC"));
    item.setData(data);

    const QJsonObject wire = item.toJson();
    const TravelItem parsed = TravelItem::fromJson(wire);
    QCOMPARE(parsed.id, item.id);
    QCOMPARE(parsed.endDate, item.endDate);
    QCOMPARE(parsed.data().value(QStringLiteral("confirmation")).toString(), QStringLiteral("ABC"));
    QVERIFY(parsed.updated.isValid());

    item.dataJson = QStringLiteral("not-json");
    QVERIFY(item.data().isEmpty());
}

void TstTravelItemStore::testHotelDateRangeFilter()
{
    TravelItemStore store;

    TravelItem hotel;
    hotel.id = QStringLiteral("span_hotel");
    hotel.itemType = QStringLiteral("hotel");
    hotel.date = QStringLiteral("2026-09-23");
    hotel.endDate = QStringLiteral("2026-09-25");
    hotel.travelerId = QStringLiteral("all");
    store.saveItem(hotel);

    QCOMPARE(store.itemsForDate(QStringLiteral("2026-09-24"), QStringLiteral("all"), true).size(), 1);
    QCOMPARE(store.itemsForDate(QStringLiteral("2026-09-26"), QStringLiteral("all"), true).size(), 0);
}

void TstTravelItemStore::testStorePersistenceRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("travel_items.json"));

    TravelItemStore writer;
    writer.setStoragePath(path);
    writer.clear();

    TravelItem item;
    item.id = QStringLiteral("persist-me");
    item.date = QStringLiteral("2026-09-23");
    item.travelerId = QStringLiteral("kelby");
    item.title = QStringLiteral("Saved");
    writer.saveItem(item);

    TravelItemStore reader;
    reader.setStoragePath(path);
    QCOMPARE(reader.findItem(QStringLiteral("persist-me")).title, QStringLiteral("Saved"));
}

void TstTravelItemStore::testRemoteSyncMergesItems()
{
    LocalHttpServer http;
    QVERIFY(http.start());

    QJsonObject remoteItem;
    remoteItem.insert(QStringLiteral("id"), QStringLiteral("remote-1"));
    remoteItem.insert(QStringLiteral("trip_id"), QStringLiteral("escape-2026"));
    remoteItem.insert(QStringLiteral("item_type"), QStringLiteral("flight"));
    remoteItem.insert(QStringLiteral("date"), QStringLiteral("2026-09-23"));
    remoteItem.insert(QStringLiteral("traveler_id"), QStringLiteral("all"));
    remoteItem.insert(QStringLiteral("title"), QStringLiteral("Remote flight"));
    remoteItem.insert(QStringLiteral("updated"), QStringLiteral("2026-09-02T00:00:00.000Z"));
    QJsonObject body;
    body.insert(QStringLiteral("items"), QJsonArray{remoteItem});
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QJsonDocument(body).toJson(QJsonDocument::Compact));

    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("items.json")));
    store.clear();

    store.refreshRemote();
    QTRY_VERIFY(!store.findItem(QStringLiteral("remote-1")).id.isEmpty());
    QCOMPARE(store.findItem(QStringLiteral("remote-1")).title, QStringLiteral("Remote flight"));
    qunsetenv("TP_TRAVEL_SYNC_URL");
}

void TstTravelItemStore::testUpdateExistingItemUsesPatch()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), QStringLiteral("/api/collections/trip_items/records"),
                200, QByteArrayLiteral("{\"id\":\"existing-1\"}"));
    http.script(QStringLiteral("PATCH"), QStringLiteral("/api/collections/trip_items/records/existing-1"),
                200, QByteArrayLiteral("{}"));

    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());
    qputenv("TP_SCOPE_ID", "scope-patch-1");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("items.json")));
    store.clear();

    TravelItem item;
    item.id = QStringLiteral("existing-1");
    item.scope = QStringLiteral("scope-patch-1");
    item.date = QStringLiteral("2026-09-23");
    item.title = QStringLiteral("First");
    store.saveItem(item);
    QTRY_VERIFY(store.isItemAcked(QStringLiteral("existing-1")));

    item.title = QStringLiteral("Updated");
    store.saveItem(item);

    QTRY_VERIFY(http.methodsSeen.contains(QStringLiteral("PATCH /api/collections/trip_items/records/existing-1")));
    qunsetenv("TP_SCOPE_ID");
    qunsetenv("TP_TRAVEL_SYNC_URL");
}

void TstTravelItemStore::testRemoveItemDeletesRemote()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("DELETE"), QStringLiteral("/api/collections/trip_items/records/del-1"),
                200, QByteArray());

    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("items.json")));
    store.clear();

    TravelItem item;
    item.id = QStringLiteral("del-1");
    item.date = QStringLiteral("2026-09-23");
    store.saveItem(item);
    store.removeItem(QStringLiteral("del-1"));

    QTRY_VERIFY(http.methodsSeen.contains(QStringLiteral("DELETE /api/collections/trip_items/records/del-1")));
    QVERIFY(store.findItem(QStringLiteral("del-1")).id.isEmpty());
    qunsetenv("TP_TRAVEL_SYNC_URL");
}

void TstTravelItemStore::testFlightLookupHttpSuccess()
{
    LocalHttpServer http;
    QVERIFY(http.start());

    QJsonObject flightData;
    flightData.insert(QStringLiteral("airline"), QStringLiteral("Delta"));
    flightData.insert(QStringLiteral("flightNumber"), QStringLiteral("1422"));
    QJsonArray legs;
    QJsonObject leg;
    leg.insert(QStringLiteral("departureAirport"), QStringLiteral("SNA"));
    leg.insert(QStringLiteral("arrivalAirport"), QStringLiteral("JFK"));
    legs.append(leg);
    flightData.insert(QStringLiteral("legs"), legs);

    QJsonObject choice;
    QJsonObject message;
    message.insert(QStringLiteral("content"), QString::fromUtf8(QJsonDocument(flightData).toJson()));
    choice.insert(QStringLiteral("message"), message);
    QJsonObject root;
    root.insert(QStringLiteral("choices"), QJsonArray{choice});
    http.script(QStringLiteral("POST"), QStringLiteral("/v1/chat/completions"), 200,
                QJsonDocument(root).toJson(QJsonDocument::Compact));

    qputenv("TP_FLEET_DOOR_URL", http.baseUrl().resolved(QUrl(QStringLiteral("/v1/chat/completions"))).toString().toUtf8());

    TravelItemViewModel vm(static_cast<QObject *>(nullptr));
    QSignalSpy spy(&vm, &TravelItemViewModel::flightLookupCompleted);
    vm.lookupFlight(QStringLiteral("Delta"), QStringLiteral("1422"), QStringLiteral("2026-09-23"));
    QVERIFY(spy.wait(5000));
    QVERIFY(spy.at(0).at(0).toBool());
    QCOMPARE(spy.at(0).at(1).toMap().value(QStringLiteral("airline")).toString(), QStringLiteral("Delta"));
    qunsetenv("TP_FLEET_DOOR_URL");
}

void TstTravelItemStore::testFlightLookupDirectFallback()
{
    // A closed port is a failed lookup. It must not invent a route, and an
    // empty TP_FLEET_DOOR_URL does not dial a host (see testFlightLookup).
    qputenv("TP_FLEET_DOOR_URL", "http://127.0.0.1:1/v1/chat/completions");

    TravelItemViewModel vm(static_cast<QObject *>(nullptr));
    QSignalSpy spy(&vm, &TravelItemViewModel::flightLookupCompleted);
    vm.lookupFlight(QStringLiteral("Delta"), QStringLiteral("1422"), QStringLiteral("2026-09-23"));
    QVERIFY(spy.wait(5000));
    QVERIFY(!spy.at(0).at(0).toBool());
    QVERIFY(!spy.at(0).at(2).toString().trimmed().isEmpty());
    QVERIFY(!resultContainsFabricatedRoute(spy.at(0).at(1)));
    QVERIFY(!vm.isLookingUpFlight());
    qunsetenv("TP_FLEET_DOOR_URL");
}

void TstTravelItemStore::testDisplayNamesAndLegsMapping()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);

    vm.saveFlight(QStringLiteral("leg-map"),
                  QStringLiteral("2026-09-23"),
                  QStringLiteral("jill"),
                  QStringLiteral("Delta"),
                  QStringLiteral("100"),
                  QStringLiteral("SNA"),
                  QStringLiteral("07:00 AM"),
                  QStringLiteral("JFK"),
                  QStringLiteral("03:00 PM"),
                  QString(),
                  QStringLiteral("12A"),
                  QString());

    QVariantMap mapped = vm.itemById(QStringLiteral("leg-map"));
    QCOMPARE(mapped.value(QStringLiteral("travelerName")).toString(), QStringLiteral("Jill"));
    QVERIFY(mapped.value(QStringLiteral("isMine")).toBool() == false);
    vm.setActiveTravelerId(QStringLiteral("jill"));
    mapped = vm.itemById(QStringLiteral("leg-map"));
    QVERIFY(mapped.value(QStringLiteral("isMine")).toBool());
    QCOMPARE(mapped.value(QStringLiteral("legs")).toList().size(), 1);

    vm.saveFlight(QStringLiteral("everyone"),
                  QStringLiteral("2026-09-23"),
                  QStringLiteral("all"),
                  QStringLiteral("UA"),
                  QStringLiteral("200"),
                  QStringLiteral("LAX"),
                  QStringLiteral("08:00 AM"),
                  QStringLiteral("SFO"),
                  QStringLiteral("09:30 AM"),
                  QString(),
                  QString(),
                  QString());
    QCOMPARE(vm.itemById(QStringLiteral("everyone")).value(QStringLiteral("travelerName")).toString(),
             QStringLiteral("Everyone"));
}

void TstTravelItemStore::testCloneWithoutSeatAppendsDetails()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);

    vm.saveFlight(QStringLiteral("no-seat-clone"),
                  QStringLiteral("2026-09-23"),
                  QStringLiteral("kelby"),
                  QStringLiteral("Delta"),
                  QStringLiteral("300"),
                  QStringLiteral("SNA"),
                  QStringLiteral("08:00 AM"),
                  QStringLiteral("JFK"),
                  QStringLiteral("04:00 PM"),
                  QString(),
                  QStringLiteral("10A"),
                  QString());

    vm.cloneForTraveler(QStringLiteral("no-seat-clone"), QStringLiteral("clint"), QString());
    const QVector<TravelItem> clintRows = store.itemsForDate(QStringLiteral("2026-09-23"), QStringLiteral("clint"), false);
    QCOMPARE(clintRows.size(), 1);
    QCOMPARE(clintRows.first().travelerId, QStringLiteral("clint"));
    QVERIFY(!clintRows.first().details.contains(QStringLiteral("Seat")));
}

void TstTravelItemStore::testShareTextMinimalFlight()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);

    vm.saveFlight(QStringLiteral("minimal-share"),
                  QStringLiteral("2026-09-23"),
                  QStringLiteral("dawnell"),
                  QStringLiteral("AA"),
                  QStringLiteral("400"),
                  QStringLiteral("ORD"),
                  QStringLiteral("09:00 AM"),
                  QStringLiteral("DFW"),
                  QStringLiteral("11:00 AM"),
                  QString(),
                  QString(),
                  QString());

    const QString text = vm.shareText(QStringLiteral("minimal-share"));
    QVERIFY(text.contains(QStringLiteral("Dawnell")));
    QVERIFY(text.contains(QStringLiteral("AA 400")));
    QVERIFY(!text.contains(QStringLiteral("Seat:")));
    QVERIFY(!text.contains(QStringLiteral("Confirmation:")));
}

void TstTravelItemStore::testSyncStatusSignals()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trip_items/records"), 500,
                QByteArrayLiteral("error"));

    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("items.json")));
    store.clear();

    TravelItemViewModel vm(&store);
    QSignalSpy failSpy(&store, &TravelItemStore::syncFailed);
    store.refreshRemote();
    QTRY_VERIFY(failSpy.count() >= 1);
    QVERIFY(!vm.lastSyncError().isEmpty());
    qunsetenv("TP_TRAVEL_SYNC_URL");
}

void TstTravelItemStore::testMultiStopPluralTitle()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);

    QVariantList legs;
    for (int i = 0; i < 3; ++i) {
        QVariantMap leg;
        leg[QStringLiteral("departureAirport")] = QStringLiteral("A%1").arg(i);
        leg[QStringLiteral("departureTime")] = QStringLiteral("08:00 AM");
        leg[QStringLiteral("arrivalAirport")] = QStringLiteral("B%1").arg(i);
        leg[QStringLiteral("arrivalTime")] = QStringLiteral("09:00 AM");
        legs.append(leg);
    }

    vm.saveFlightWithLegs(QStringLiteral("three-stop"),
                          QStringLiteral("2026-09-23"),
                          QString(),
                          QStringLiteral("DL"),
                          QStringLiteral("500"),
                          QString(),
                          QString(),
                          QString(),
                          legs);

    const QString title = vm.itemById(QStringLiteral("three-stop")).value(QStringLiteral("title")).toString();
    QVERIFY(title.contains(QStringLiteral("2 stops")));
}

void TstTravelItemStore::testRemoteSyncRejectsInvalidJson()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QByteArrayLiteral("not-json"));

    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("items.json")));
    store.clear();

    QSignalSpy failSpy(&store, &TravelItemStore::syncFailed);
    store.refreshRemote();
    QTRY_VERIFY(failSpy.count() >= 1);
    QVERIFY(store.lastError().contains(QStringLiteral("invalid JSON")));
    qunsetenv("TP_TRAVEL_SYNC_URL");
}

void TstTravelItemStore::testNewItemPostsToRemote()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QByteArrayLiteral("{}"));

    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("items.json")));
    store.clear();

    TravelItem item;
    item.date = QStringLiteral("2026-09-23");
    item.title = QStringLiteral("Brand new");
    item.scope = QStringLiteral("scope-1");
    store.saveItem(item);

    QTRY_VERIFY(http.methodsSeen.contains(QStringLiteral("POST /api/collections/trip_items/records")));
    qunsetenv("TP_TRAVEL_SYNC_URL");
}

void TstTravelItemStore::testFlightLookupMarkdownJson()
{
    LocalHttpServer http;
    QVERIFY(http.start());

    QJsonObject flightData;
    flightData.insert(QStringLiteral("airline"), QStringLiteral("UA"));
    flightData.insert(QStringLiteral("flightNumber"), QStringLiteral("900"));
    flightData.insert(QStringLiteral("legs"), QJsonArray{QJsonObject{
        {QStringLiteral("departureAirport"), QStringLiteral("LAX")},
        {QStringLiteral("arrivalAirport"), QStringLiteral("SFO")},
    }});

    const QString wrapped = QStringLiteral("```json\n%1\n```").arg(QString::fromUtf8(QJsonDocument(flightData).toJson()));

    QJsonObject choice;
    choice.insert(QStringLiteral("message"), QJsonObject{{QStringLiteral("content"), wrapped}});
    QJsonObject root;
    root.insert(QStringLiteral("choices"), QJsonArray{choice});
    http.script(QStringLiteral("POST"), QStringLiteral("/v1/chat/completions"), 200,
                QJsonDocument(root).toJson(QJsonDocument::Compact));

    qputenv("TP_FLEET_DOOR_URL",
            http.baseUrl().resolved(QUrl(QStringLiteral("/v1/chat/completions"))).toString().toUtf8());

    TravelItemViewModel vm(static_cast<QObject *>(nullptr));
    QSignalSpy spy(&vm, &TravelItemViewModel::flightLookupCompleted);
    vm.lookupFlight(QStringLiteral("UA"), QStringLiteral("900"), QStringLiteral("2026-09-23"));
    QVERIFY(spy.wait(5000));
    QVERIFY(spy.at(0).at(0).toBool());
    QCOMPARE(spy.at(0).at(1).toMap().value(QStringLiteral("flightNumber")).toString(), QStringLiteral("900"));
    qunsetenv("TP_FLEET_DOOR_URL");
}

void TstTravelItemStore::testShareItemEmptyIsNoOp()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);
    vm.shareItem(QStringLiteral("missing-id"));
    QVERIFY(vm.shareText(QStringLiteral("missing-id")).isEmpty());
}

void TstTravelItemStore::testShareTextIncludesNotes()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);
    vm.saveFlight(QStringLiteral("notes-flight"),
                  QStringLiteral("2026-09-23"),
                  QStringLiteral("kelby"),
                  QStringLiteral("DL"),
                  QStringLiteral("55"),
                  QStringLiteral("SNA"),
                  QStringLiteral("07:00 AM"),
                  QStringLiteral("JFK"),
                  QStringLiteral("03:00 PM"),
                  QStringLiteral("ABC123"),
                  QStringLiteral("12A"),
                  QStringLiteral("Window preferred"));
    const QString text = vm.shareText(QStringLiteral("notes-flight"));
    QVERIFY(text.contains(QStringLiteral("Notes: Window preferred")));
    QVERIFY(text.contains(QStringLiteral("Confirmation: ABC123")));
    QVERIFY(text.contains(QStringLiteral("Seat: 12A")));
    vm.shareItem(QStringLiteral("notes-flight"));
}

void TstTravelItemStore::testFlightLookupFallsBackOnBadHttpBody()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), QStringLiteral("/v1/chat/completions"), 200,
                QByteArrayLiteral("not-json-at-all"));
    qputenv("TP_FLEET_DOOR_URL",
            http.baseUrl().resolved(QUrl(QStringLiteral("/v1/chat/completions"))).toString().toUtf8());

    TravelItemViewModel vm(static_cast<QObject *>(nullptr));
    QSignalSpy spy(&vm, &TravelItemViewModel::flightLookupCompleted);
    vm.lookupFlight(QStringLiteral("Delta"), QStringLiteral("1422"), QStringLiteral("2026-09-23"));
    QVERIFY(spy.wait(5000));
    QVERIFY(!spy.at(0).at(0).toBool());
    QVERIFY(!spy.at(0).at(2).toString().trimmed().isEmpty());
    QVERIFY(!resultContainsFabricatedRoute(spy.at(0).at(1)));
    qunsetenv("TP_FLEET_DOOR_URL");
}

void TstTravelItemStore::testBareFlightMapsOneLeg()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);

    TravelItem item;
    item.id = QStringLiteral("bare");
    item.itemType = QStringLiteral("flight");
    item.date = QStringLiteral("2026-09-23");
    item.travelerId = QStringLiteral("kelby");
    QJsonObject data;
    data.insert(QStringLiteral("airline"), QStringLiteral("DL"));
    data.insert(QStringLiteral("flightNumber"), QStringLiteral("9"));
    data.insert(QStringLiteral("departureAirport"), QStringLiteral("SNA"));
    data.insert(QStringLiteral("departureTime"), QStringLiteral("07:00 AM"));
    data.insert(QStringLiteral("arrivalAirport"), QStringLiteral("JFK"));
    data.insert(QStringLiteral("arrivalTime"), QStringLiteral("03:00 PM"));
    data.insert(QStringLiteral("seat"), QStringLiteral("12A"));
    item.setData(data);
    store.saveItem(item);

    const QVariantList legs = vm.itemById(QStringLiteral("bare")).value(QStringLiteral("legs")).toList();
    QCOMPARE(legs.size(), 1);
    QCOMPARE(legs.first().toMap().value(QStringLiteral("departureCity")).toString(), QStringLiteral("SNA"));
    QCOMPARE(legs.first().toMap().value(QStringLiteral("arrivalCity")).toString(), QStringLiteral("JFK"));
    QCOMPARE(legs.first().toMap().value(QStringLiteral("legIndex")).toInt(), 1);
}

void TstTravelItemStore::testNullStoreAndRepeatSetStore()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("travel_items.json"));
    QFile seed(path);
    QVERIFY(seed.open(QIODevice::WriteOnly));
    seed.write("[]");
    seed.close();

    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QByteArrayLiteral("{\"items\":[]}"));
    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());

    TravelItemStore store;
    store.setStoragePath(path);
    TravelItemViewModel vm(&store);
    vm.setStore(&store);
    QTRY_VERIFY_WITH_TIMEOUT(!store.isSyncing(), 5000);
    QVERIFY(!vm.isSyncing());

    vm.setStore(nullptr);
    QVERIFY(!vm.isSyncing());
    QVERIFY(vm.lastSyncError().isEmpty());
    QVERIFY(vm.itemsForDate(QStringLiteral("2026-09-23")).isEmpty());
    QVERIFY(vm.itemById(QStringLiteral("bare")).isEmpty());
    QVERIFY(vm.shareText(QStringLiteral("bare")).isEmpty());
    vm.saveFlightWithLegs(QStringLiteral("x"), QStringLiteral("2026-09-23"), QString(),
                          QStringLiteral("DL"), QStringLiteral("1"), QString(), QString(),
                          QString(), QVariantList());
    vm.saveHotel(QStringLiteral("h"), QStringLiteral("2026-09-23"), QStringLiteral("2026-09-24"),
                 QString(), QStringLiteral("Inn"), QString(), QString(), QString(), QString());
    vm.cloneForTraveler(QStringLiteral("bare"), QStringLiteral("jill"), QStringLiteral("1A"));
    vm.setStore(&store);
    vm.cloneForTraveler(QStringLiteral("missing"), QStringLiteral("jill"), QStringLiteral("1A"));
    QCOMPARE(store.itemsForDate(QStringLiteral("2026-09-23"), QStringLiteral("jill"), false).size(), 0);
    qunsetenv("TP_TRAVEL_SYNC_URL");
}

void TstTravelItemStore::testLookupEmptyChoicesAndNonObjectContent()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), QStringLiteral("/v1/chat/completions"), 200,
                QByteArrayLiteral("{\"choices\":[]}"));
    qputenv("TP_FLEET_DOOR_URL",
            http.baseUrl().resolved(QUrl(QStringLiteral("/v1/chat/completions"))).toString().toUtf8());

    TravelItemViewModel vm(static_cast<QObject *>(nullptr));
    QSignalSpy emptySpy(&vm, &TravelItemViewModel::flightLookupCompleted);
    vm.lookupFlight(QStringLiteral("Delta"), QStringLiteral("1423"), QStringLiteral("2026-09-23"));
    QVERIFY(emptySpy.wait(5000));
    QVERIFY(!emptySpy.at(0).at(0).toBool());
    QVERIFY(!emptySpy.at(0).at(2).toString().trimmed().isEmpty());
    QVERIFY(!resultContainsFabricatedRoute(emptySpy.at(0).at(1)));

    http.script(QStringLiteral("POST"), QStringLiteral("/v1/chat/completions"), 200,
                QByteArrayLiteral("{\"choices\":[{\"message\":{\"content\":\"[]\"}}]}"));
    QSignalSpy badSpy(&vm, &TravelItemViewModel::flightLookupCompleted);
    vm.lookupFlight(QStringLiteral("Delta"), QStringLiteral("1422"), QStringLiteral("2026-09-23"));
    QVERIFY(badSpy.wait(5000));
    QVERIFY(!badSpy.at(0).at(0).toBool());
    QVERIFY(!badSpy.at(0).at(2).toString().trimmed().isEmpty());
    QVERIFY(!resultContainsFabricatedRoute(badSpy.at(0).at(1)));
    qunsetenv("TP_FLEET_DOOR_URL");
}

void TstTravelItemStore::testCloneMissingIdAndAppendsSeat()
{
    TravelItemStore store;
    TravelItemViewModel vm(&store);
    vm.saveFlight(QStringLiteral("seat-src"),
                  QStringLiteral("2026-09-23"),
                  QStringLiteral("kelby"),
                  QStringLiteral("Delta"),
                  QStringLiteral("10"),
                  QStringLiteral("SNA"),
                  QStringLiteral("07:00 AM"),
                  QStringLiteral("JFK"),
                  QStringLiteral("03:00 PM"),
                  QString(),
                  QString(),
                  QString());
    vm.cloneForTraveler(QStringLiteral("seat-src"), QStringLiteral("jill"), QStringLiteral("14C"));
    const QVector<TravelItem> rows = store.itemsForDate(QStringLiteral("2026-09-23"), QStringLiteral("jill"), false);
    QCOMPARE(rows.size(), 1);
    QVERIFY(rows.first().details.contains(QStringLiteral("Seat 14C")));
}

void TstTravelItemStore::testStoreLoadSaveEdgesAndRemoteMerge()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QByteArrayLiteral("{\"items\":[]}"));
    http.script(QStringLiteral("POST"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QByteArrayLiteral("{}"));
    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());

    const QString objectPath = dir.filePath(QStringLiteral("object.json"));
    QFile objectFile(objectPath);
    QVERIFY(objectFile.open(QIODevice::WriteOnly));
    objectFile.write("{}");
    objectFile.close();
    TravelItemStore objectStore;
    objectStore.setStoragePath(objectPath);
    QVERIFY(objectStore.items().isEmpty());

    TravelItemStore blocked;
    blocked.setStoragePath(dir.path());
    TravelItem blockedItem;
    blockedItem.id = QStringLiteral("blocked");
    blockedItem.date = QStringLiteral("2026-09-23");
    blocked.saveItem(blockedItem);
    QCOMPARE(blocked.findItem(QStringLiteral("blocked")).id, QStringLiteral("blocked"));

    const QString path = dir.filePath(QStringLiteral("items.json"));
    TravelItemStore store;
    store.setStoragePath(path);
    store.clear();
    store.removeItem(QStringLiteral("not-here"));

    TravelItem local;
    local.id = QStringLiteral("local-1");
    local.date = QStringLiteral("2026-09-23");
    local.title = QStringLiteral("Old");
    store.saveItem(local);

    QJsonObject newer;
    newer.insert(QStringLiteral("id"), QStringLiteral("local-1"));
    newer.insert(QStringLiteral("title"), QStringLiteral("Newer"));
    newer.insert(QStringLiteral("date"), QStringLiteral("2026-09-23"));
    newer.insert(QStringLiteral("updated"), QStringLiteral("2099-01-01T00:00:00.000Z"));
    QJsonArray remoteItems;
    remoteItems.append(QJsonValue(QStringLiteral("skip-me")));
    remoteItems.append(QJsonObject());
    remoteItems.append(newer);
    QJsonObject body;
    body.insert(QStringLiteral("items"), remoteItems);
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QJsonDocument(body).toJson(QJsonDocument::Compact));
    http.script(QStringLiteral("DELETE"), QStringLiteral("/api/collections/trip_items/records/local-1"),
                500, QByteArrayLiteral("no"));

    QSignalSpy failSpy(&store, &TravelItemStore::syncFailed);
    QVERIFY(store.isSyncing() == store.isSyncing());
    store.refreshRemote();
    QTRY_VERIFY_WITH_TIMEOUT(!store.isSyncing(), 5000);
    QCOMPARE(store.findItem(QStringLiteral("local-1")).title, QStringLiteral("Old"));
    QVERIFY(store.isItemDirty(QStringLiteral("local-1")));

    store.removeItem(QStringLiteral("local-1"));
    QTRY_VERIFY(failSpy.count() >= 1);
    QVERIFY(store.lastError().contains(QStringLiteral("Remote delete failed")));
    qunsetenv("TP_TRAVEL_SYNC_URL");
}

void TstTravelItemStore::remoteWriteSendsBearerTripAndScope()
{
    LocalHttpServer http;
    QVERIFY(http.start());

    const QString token = tokenExpiringAt(QDateTime::currentDateTimeUtc().addDays(1));
    QJsonObject record;
    record.insert(QStringLiteral("id"), QStringLiteral("u1"));
    QJsonObject auth;
    auth.insert(QStringLiteral("token"), token);
    auth.insert(QStringLiteral("record"), record);
    http.script(QStringLiteral("POST"), QStringLiteral("/api/collections/users/auth-with-password"),
                200, QJsonDocument(auth).toJson(QJsonDocument::Compact));
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QByteArrayLiteral("{\"items\":[]}"));
    http.script(QStringLiteral("POST"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QByteArrayLiteral("{}"));

    const QString base = QStringLiteral("http://127.0.0.1:%1").arg(http.server.serverPort());
    qunsetenv("TP_TRAVEL_SYNC_URL");
    qputenv("TP_URL", base.toUtf8());
    qputenv("TP_ARTWORK_EMAIL", "artwork-client@tripplanner.local");
    qputenv("TP_ARTWORK_PASSWORD", "secret");
    qputenv("TP_SCOPE_ID", "scope-1");
    qputenv("TP_TRIP_ID", "escape-2026");

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("items.json")));

    const QString bearer = QStringLiteral("Authorization: Bearer ") + token;
    auto sawFilter = [&]() {
        for (const QByteArray &raw : http.rawRequests) {
            const QString text = QString::fromUtf8(raw);
            if (!text.startsWith(QStringLiteral("GET ")) || !text.contains(bearer))
                continue;
            if (text.contains(QStringLiteral("trip_id")))
                return false;
            const int start = text.indexOf(QLatin1Char(' '));
            const int end = text.indexOf(QLatin1Char(' '), start + 1);
            const QUrl url(QStringLiteral("http://127.0.0.1") + text.mid(start + 1, end - start - 1));
            if (QUrlQuery(url).queryItemValue(QStringLiteral("filter"))
                == QStringLiteral("(trip=\"escape-2026\")"))
                return true;
        }
        return false;
    };
    QTRY_VERIFY_WITH_TIMEOUT(sawFilter(), 5000);

    TravelItem item;
    item.itemType = QStringLiteral("flight");
    item.date = QStringLiteral("2026-09-23");
    item.travelerId = QStringLiteral("kelby");
    item.title = QStringLiteral("DL 1");
    store.saveItem(item);

    auto sawPost = [&]() {
        for (const QByteArray &raw : http.rawRequests) {
            const QString text = QString::fromUtf8(raw);
            if (!text.startsWith(QStringLiteral("POST ")))
                continue;
            if (!text.contains(QStringLiteral("/api/collections/trip_items/records")))
                continue;
            if (!text.contains(bearer))
                return false;
            if (text.contains(QStringLiteral("trip_id")))
                return false;
            if (!text.contains(QStringLiteral("\"trip\":\"escape-2026\"")))
                return false;
            if (!text.contains(QStringLiteral("\"scope\":\"scope-1\"")))
                return false;
            return true;
        }
        return false;
    };
    QTRY_VERIFY_WITH_TIMEOUT(sawPost(), 5000);

    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_EMAIL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qunsetenv("TP_SCOPE_ID");
    qunsetenv("TP_TRIP_ID");
}

void TstTravelItemStore::remoteCreatePostsConfiguredTripId()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QByteArrayLiteral("{\"items\":[]}"));
    http.script(QStringLiteral("POST"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QByteArrayLiteral("{}"));

    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());
    qputenv("TP_TRIP_ID", "voyage-44");
    qputenv("TP_SCOPE_ID", "scope-1");

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("items.json")));

    auto sawFilter = [&]() {
        for (const QByteArray &raw : http.rawRequests) {
            const QString text = QString::fromUtf8(raw);
            if (!text.startsWith(QStringLiteral("GET ")))
                continue;
            const int start = text.indexOf(QLatin1Char(' '));
            const int end = text.indexOf(QLatin1Char(' '), start + 1);
            const QUrl url(QStringLiteral("http://127.0.0.1") + text.mid(start + 1, end - start - 1));
            if (QUrlQuery(url).queryItemValue(QStringLiteral("filter"))
                == QStringLiteral("(trip=\"voyage-44\")"))
                return true;
        }
        return false;
    };
    QTRY_VERIFY_WITH_TIMEOUT(sawFilter(), 5000);

    TravelItem item;
    item.itemType = QStringLiteral("flight");
    item.date = QStringLiteral("2026-09-23");
    item.title = QStringLiteral("DL 1");
    store.saveItem(item);

    auto sawPost = [&]() {
        for (const QByteArray &raw : http.rawRequests) {
            const QString text = QString::fromUtf8(raw);
            if (!text.startsWith(QStringLiteral("POST ")))
                continue;
            if (!text.contains(QStringLiteral("/api/collections/trip_items/records")))
                continue;
            if (text.contains(QStringLiteral("escape-2026")))
                return false;
            if (!text.contains(QStringLiteral("\"trip\":\"voyage-44\"")))
                return false;
            return true;
        }
        return false;
    };
    QTRY_VERIFY_WITH_TIMEOUT(sawPost(), 5000);

    qunsetenv("TP_TRAVEL_SYNC_URL");
    qunsetenv("TP_TRIP_ID");
    qunsetenv("TP_SCOPE_ID");
}

void TstTravelItemStore::remoteCreateSendsIdentityScope()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QByteArrayLiteral("{\"items\":[]}"));
    http.script(QStringLiteral("POST"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QByteArrayLiteral("{}"));

    qunsetenv("TP_SCOPE_ID");
    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString cacheRoot = dir.filePath(QStringLiteral("days"));
    QVERIFY(QDir().mkpath(cacheRoot));
    DayIdentitySnapshot snapshot;
    snapshot.trip.id = QStringLiteral("voyage-44");
    snapshot.trip.start = QDate(2026, 9, 1);
    snapshot.trip.end = QDate(2026, 9, 30);
    snapshot.liveDate = QDate(2026, 9, 23);
    DayIdentityRow day;
    day.id = QStringLiteral("day-23");
    day.date = snapshot.liveDate;
    day.scope = QStringLiteral("scope-held-by-day");
    snapshot.days.append(day);
    QVERIFY(DayIdentityCache(cacheRoot).write(snapshot));

    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("items.json")));
    store.setIdentityCacheRoot(cacheRoot);

    TravelItem item;
    item.itemType = QStringLiteral("flight");
    item.date = QStringLiteral("2026-09-23");
    item.title = QStringLiteral("DL 9");
    QVERIFY(item.scope.isEmpty());
    store.saveItem(item);

    auto sawPost = [&]() {
        for (const QByteArray &raw : http.rawRequests) {
            const QString text = QString::fromUtf8(raw);
            if (!text.startsWith(QStringLiteral("POST ")))
                continue;
            if (!text.contains(QStringLiteral("/api/collections/trip_items/records")))
                continue;
            if (!text.contains(QStringLiteral("\"scope\":\"scope-held-by-day\"")))
                return false;
            return true;
        }
        return false;
    };
    QTRY_VERIFY_WITH_TIMEOUT(sawPost(), 5000);

    qunsetenv("TP_TRAVEL_SYNC_URL");
}

void TstTravelItemStore::remoteCreateWithoutScopeDoesNotPost()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QByteArrayLiteral("{\"items\":[]}"));
    http.script(QStringLiteral("POST"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QByteArrayLiteral("{}"));

    qunsetenv("TP_SCOPE_ID");
    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString cacheRoot = dir.filePath(QStringLiteral("empty-days"));
    QVERIFY(QDir().mkpath(cacheRoot));

    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("items.json")));
    store.setIdentityCacheRoot(cacheRoot);

    QSignalSpy failSpy(&store, &TravelItemStore::syncFailed);
    TravelItem item;
    item.date = QStringLiteral("2026-09-23");
    item.title = QStringLiteral("No scope");
    QVERIFY(item.scope.isEmpty());
    store.saveItem(item);

    QTRY_VERIFY(failSpy.count() >= 1);
    QVERIFY(store.lastError().contains(QStringLiteral("Remote save failed")));
    QVERIFY(store.lastError().contains(QStringLiteral("scope is required")));
    for (const QByteArray &raw : http.rawRequests) {
        const QString text = QString::fromUtf8(raw);
        QVERIFY(!text.startsWith(QStringLiteral("POST ")));
    }

    qunsetenv("TP_TRAVEL_SYNC_URL");
}

void TstTravelItemStore::testFailedLookupDoesNotFabricateRoute()
{
    qunsetenv("TP_FLEET_DOOR_URL");
    TravelItemViewModel offline(static_cast<QObject *>(nullptr));
    QSignalSpy evenSpy(&offline, &TravelItemViewModel::flightLookupCompleted);
    offline.lookupFlight(QStringLiteral("Delta"), QStringLiteral("1422"), QStringLiteral("2026-09-23"));
    QCOMPARE(evenSpy.count(), 1);
    QVERIFY(!evenSpy.at(0).at(0).toBool());
    QCOMPARE(evenSpy.at(0).at(2).toString(), QStringLiteral("Flight lookup is offline."));
    QVERIFY(!resultContainsFabricatedRoute(evenSpy.at(0).at(1)));

    QSignalSpy oddSpy(&offline, &TravelItemViewModel::flightLookupCompleted);
    offline.lookupFlight(QStringLiteral("Delta"), QStringLiteral("1423"), QStringLiteral("2026-09-23"));
    QCOMPARE(oddSpy.count(), 1);
    QVERIFY(!oddSpy.at(0).at(0).toBool());
    QVERIFY(!resultContainsFabricatedRoute(oddSpy.at(0).at(1)));

    qputenv("TP_FLEET_DOOR_URL", "http://127.0.0.1:1/v1/chat/completions");
    TravelItemViewModel failed(static_cast<QObject *>(nullptr));
    QSignalSpy failSpy(&failed, &TravelItemViewModel::flightLookupCompleted);
    failed.lookupFlight(QStringLiteral("Delta"), QStringLiteral("1422"), QStringLiteral("2026-09-23"));
    QVERIFY(failSpy.wait(5000));
    QVERIFY(!failSpy.at(0).at(0).toBool());
    QVERIFY(!failSpy.at(0).at(2).toString().trimmed().isEmpty());
    QVERIFY(!resultContainsFabricatedRoute(failSpy.at(0).at(1)));
    QVERIFY(!failed.isLookingUpFlight());
    qunsetenv("TP_FLEET_DOOR_URL");
}

void TstTravelItemStore::testDisplayNameDoesNotMatchTravelerId()
{
    SettingsOrgGuard guard;
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlannerTravelerIdTest"));
    QCoreApplication::setApplicationName(QStringLiteral("TripPlannerTravelerIdTest"));
    QSettings().clear();

    OnboardingViewModel *onb = OnboardingViewModel::instance();
    onb->selectTraveler(QStringLiteral("Kelby"));
    QCOMPARE(onb->currentTraveler(), QStringLiteral("Kelby"));
    QCOMPARE(onb->currentTravelerId(), QStringLiteral("kelby"));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("items.json")));
    store.clear();

    TravelItem kelby;
    kelby.id = QStringLiteral("kelby-flight");
    kelby.itemType = QStringLiteral("flight");
    kelby.date = QStringLiteral("2026-09-23");
    kelby.travelerId = QStringLiteral("kelby");
    kelby.title = QStringLiteral("Kelby flight");
    store.saveItem(kelby);

    TravelItem jill;
    jill.id = QStringLiteral("jill-flight");
    jill.itemType = QStringLiteral("flight");
    jill.date = QStringLiteral("2026-09-23");
    jill.travelerId = QStringLiteral("jill");
    jill.title = QStringLiteral("Jill flight");
    store.saveItem(jill);

    const QString date = QStringLiteral("2026-09-23");
    QCOMPARE(store.itemsForDate(date, onb->currentTraveler(), false).size(), 0);
    const QVector<TravelItem> byId = store.itemsForDate(date, onb->currentTravelerId(), false);
    QCOMPARE(byId.size(), 1);
    QCOMPARE(byId.first().id, QStringLiteral("kelby-flight"));

    TravelItemViewModel vm(&store);
    vm.setActiveFilter(QStringLiteral("mine"));
    vm.setActiveTravelerId(QString());
    const QVariantList rows = vm.itemsForDate(date);
    QCOMPARE(rows.size(), 1);
    QCOMPARE(rows.first().toMap().value(QStringLiteral("id")).toString(), QStringLiteral("kelby-flight"));
    QCOMPARE(rows.first().toMap().value(QStringLiteral("travelerName")).toString(), QStringLiteral("Kelby"));
    QVERIFY(rows.first().toMap().value(QStringLiteral("isMine")).toBool());
}

void TstTravelItemStore::refreshKeepsANewerLocalRowAndNamesAnHttpError()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trip_items/records"), 500,
                QByteArray());
    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("items.json")));
    TravelItem local;
    local.id = QStringLiteral("local-1");
    local.date = QStringLiteral("2026-09-23");
    local.title = QStringLiteral("Local");
    store.saveItem(local);

    QSignalSpy failSpy(&store, &TravelItemStore::syncFailed);
    store.refreshRemote();
    QTRY_VERIFY(failSpy.count() >= 1);
    QVERIFY(store.lastError().contains(QStringLiteral("HTTP 500")));

    QJsonObject older;
    older.insert(QStringLiteral("id"), QStringLiteral("local-1"));
    older.insert(QStringLiteral("title"), QStringLiteral("Stale"));
    older.insert(QStringLiteral("date"), QStringLiteral("2026-09-23"));
    older.insert(QStringLiteral("updated"), QStringLiteral("2000-01-01T00:00:00.000Z"));
    QJsonObject nameless;
    nameless.insert(QStringLiteral("title"), QStringLiteral("no id"));
    QJsonObject fresh;
    fresh.insert(QStringLiteral("id"), QStringLiteral("remote-2"));
    fresh.insert(QStringLiteral("title"), QStringLiteral("Added"));
    fresh.insert(QStringLiteral("date"), QStringLiteral("2026-09-23"));
    fresh.insert(QStringLiteral("updated"), QStringLiteral("2099-01-01T00:00:00.000Z"));
    QJsonArray items;
    items.append(older);
    items.append(nameless);
    items.append(fresh);
    QJsonObject body;
    body.insert(QStringLiteral("items"), items);
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QJsonDocument(body).toJson(QJsonDocument::Compact));
    store.refreshRemote();
    QTRY_COMPARE(store.findItem(QStringLiteral("remote-2")).title, QStringLiteral("Added"));
    QCOMPARE(store.findItem(QStringLiteral("local-1")).title, QStringLiteral("Local"));
    QCOMPARE(store.findItem(QStringLiteral("")).id, QString());
    qunsetenv("TP_TRAVEL_SYNC_URL");
}

void TstTravelItemStore::refreshKeepsDirtyLocalBookingWhenRemoteIsNewer()
{
    // A dirty local booking must survive a newer remote copy. Last-write-wins
    // would replace "Local cabin" and clear the dirty flag.
    LocalHttpServer http;
    QVERIFY(http.start());

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("items.json")));
    store.clear();

    const QDateTime localStamp(QDate(2026, 1, 2), QTime(3, 4, 5), QTimeZone::UTC);
    FixedClock clock(localStamp);
    store.setClock(clock);

    TravelItem local;
    local.id = QStringLiteral("booklocal000001");
    local.itemType = QStringLiteral("hotel");
    local.date = QStringLiteral("2026-09-23");
    local.title = QStringLiteral("Local cabin");
    local.details = QStringLiteral("Deck 8");
    store.saveItem(local);
    QVERIFY(store.isItemDirty(local.id));

    ContestedSheetModel sheet;
    ContestedSheetModel::install(&sheet);
    struct SheetGuard {
        ~SheetGuard() { ContestedSheetModel::install(nullptr); }
    } guard;

    QJsonObject remote;
    remote.insert(QStringLiteral("id"), local.id);
    remote.insert(QStringLiteral("item_type"), QStringLiteral("hotel"));
    remote.insert(QStringLiteral("date"), QStringLiteral("2026-09-23"));
    remote.insert(QStringLiteral("title"), QStringLiteral("Remote cabin"));
    remote.insert(QStringLiteral("details"), QStringLiteral("Deck 12"));
    remote.insert(QStringLiteral("updated"), QStringLiteral("2099-01-01T00:00:00.000Z"));
    remote.insert(QStringLiteral("updated_by"), QStringLiteral("Jill"));
    QJsonObject body;
    body.insert(QStringLiteral("items"), QJsonArray{remote});
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QJsonDocument(body).toJson(QJsonDocument::Compact));

    const QUrl records = http.baseUrl();
    QUrl origin;
    origin.setScheme(records.scheme());
    origin.setHost(records.host());
    origin.setPort(records.port());
    store.configureEndpoint(origin.toString());
    QVERIFY(!store.isSyncing());
    store.refreshRemote();
    QVERIFY(store.isSyncing());
    QTRY_VERIFY_WITH_TIMEOUT(!store.isSyncing(), 5000);

    QCOMPARE(store.findItem(local.id).title, QStringLiteral("Local cabin"));
    QCOMPARE(store.findItem(local.id).details, QStringLiteral("Deck 8"));
    QVERIFY(store.isItemDirty(local.id));
    QVERIFY(sheet.hasContest());
    QVERIFY(sheet.contestedFields().contains(QStringLiteral("title")));
    QVERIFY(sheet.contestedFields().contains(QStringLiteral("details")));
    for (const QString &seen : http.methodsSeen) {
        QVERIFY2(!seen.startsWith(QStringLiteral("POST ")), qPrintable(seen));
        QVERIFY2(!seen.startsWith(QStringLiteral("PATCH ")), qPrintable(seen));
    }
}

void TstTravelItemStore::identityScopeFallsThroughTheDayThenTheLiveDayThenAnyScope()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QByteArrayLiteral("{\"items\":[]}"));
    http.script(QStringLiteral("POST"), QStringLiteral("/api/collections/trip_items/records"), 200,
                QByteArrayLiteral("{}"));
    qunsetenv("TP_SCOPE_ID");
    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString cacheRoot = dir.filePath(QStringLiteral("days"));
    QVERIFY(QDir().mkpath(cacheRoot));

    DayIdentitySnapshot liveOnly;
    liveOnly.liveDate = QDate(2026, 9, 23);
    DayIdentityRow live;
    live.date = liveOnly.liveDate;
    live.scope = QStringLiteral("  scope-live  ");
    liveOnly.days.append(live);
    QVERIFY(DayIdentityCache(cacheRoot).write(liveOnly));

    FakeArtworkTransport transport;
    AssetChannel channel(transport, kDayIdentityDescriptor);
    TravelItemStore::followIdentity(&channel);
    TravelItemStore::unfollowIdentity(nullptr);

    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("items.json")));
    store.setIdentityCacheRoot(cacheRoot);

    TravelItem otherDay;
    otherDay.date = QStringLiteral("2026-09-01");
    otherDay.title = QStringLiteral("Other day");
    store.saveItem(otherDay);
    TravelItemStore::unfollowIdentity(&channel);

    auto postedScope = [&](const QString &scope) {
        const QString needle = QStringLiteral("\"scope\":\"") + scope + QStringLiteral("\"");
        for (const QByteArray &raw : http.rawRequests) {
            const QString text = QString::fromUtf8(raw);
            if (text.startsWith(QStringLiteral("POST "))
                && text.contains(QStringLiteral("/api/collections/trip_items/records"))
                && text.contains(needle))
                return true;
        }
        return false;
    };
    QTRY_VERIFY_WITH_TIMEOUT(postedScope(QStringLiteral("scope-live")), 5000);

    DayIdentitySnapshot anyDay;
    anyDay.liveDate = QDate(2026, 9, 23);
    DayIdentityRow blankLive;
    blankLive.date = anyDay.liveDate;
    blankLive.scope = QStringLiteral("   ");
    DayIdentityRow later;
    later.date = QDate(2026, 9, 30);
    later.scope = QStringLiteral("scope-any");
    anyDay.days.append(blankLive);
    anyDay.days.append(later);
    QVERIFY(DayIdentityCache(cacheRoot).write(anyDay));

    TravelItem fallback;
    fallback.date = QStringLiteral("not-a-date");
    fallback.title = QStringLiteral("Fallback");
    store.saveItem(fallback);
    QTRY_VERIFY_WITH_TIMEOUT(postedScope(QStringLiteral("scope-any")), 5000);

    DayIdentitySnapshot none;
    none.liveDate = QDate(2026, 9, 23);
    DayIdentityRow blank;
    blank.date = none.liveDate;
    blank.scope = QStringLiteral(" ");
    none.days.append(blank);
    QVERIFY(DayIdentityCache(cacheRoot).write(none));

    QSignalSpy failSpy(&store, &TravelItemStore::syncFailed);
    TravelItem quiet;
    quiet.date = QStringLiteral("2026-09-02");
    quiet.title = QStringLiteral("No scope left");
    store.saveItem(quiet);
    QTRY_VERIFY(failSpy.count() >= 1);
    QVERIFY(store.lastError().contains(QStringLiteral("scope is required")));
    qunsetenv("TP_TRAVEL_SYNC_URL");
}


void TstTravelItemStore::testActiveTripIsolationFiltersItemsAcrossTrips()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("multi_trip_items.json")));
    store.clear();

    store.setActiveTripId(QStringLiteral("trp000000000001"));
    TravelItem flightA;
    flightA.itemType = QStringLiteral("flight");
    flightA.date = QStringLiteral("2026-07-10");
    flightA.title = QStringLiteral("DL 101: LAX -> ANC");
    store.saveItem(flightA);

    store.setActiveTripId(QStringLiteral("trp000000000002"));
    TravelItem flightB;
    flightB.itemType = QStringLiteral("flight");
    flightB.date = QStringLiteral("2026-07-10");
    flightB.title = QStringLiteral("JL 61: LAX -> NRT");
    store.saveItem(flightB);

    QCOMPARE(store.itemsForDate(QStringLiteral("2026-07-10")).size(), 1);
    QCOMPARE(store.itemsForDate(QStringLiteral("2026-07-10")).first().title,
             QStringLiteral("JL 61: LAX -> NRT"));

    store.setActiveTripId(QStringLiteral("trp000000000001"));
    QCOMPARE(store.itemsForDate(QStringLiteral("2026-07-10")).size(), 1);
    QCOMPARE(store.itemsForDate(QStringLiteral("2026-07-10")).first().title,
             QStringLiteral("DL 101: LAX -> ANC"));
}

void TstTravelItemStore::testOfflineCreateEditedBeforeAckRetriesPostNeverPatch()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), QStringLiteral("/api/collections/trip_items/records"),
                503, QByteArrayLiteral("{\"message\":\"offline\"}"));

    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());
    qputenv("TP_SCOPE_ID", "scope-offline-1");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("offline_create.json"));

    {
        TravelItemStore store;
        store.setStoragePath(path);
        store.clear();

        TravelItem item;
        item.id = QStringLiteral("unacked00000001");
        item.scope = QStringLiteral("scope-offline-1");
        item.date = QStringLiteral("2026-09-23");
        item.title = QStringLiteral("Draft 1");
        store.saveItem(item);
        QTRY_VERIFY(!http.methodsSeen.isEmpty());
        QVERIFY(!store.isItemAcked(item.id));
        QVERIFY(store.isItemDirty(item.id));

        // Edit again while still un-acked: must retry POST, never PATCH an uncreated ID!
        http.methodsSeen.clear();
        http.script(QStringLiteral("POST"), QStringLiteral("/api/collections/trip_items/records"),
                    200, QByteArrayLiteral("{\"id\":\"unacked00000001\"}"));
        item.title = QStringLiteral("Draft 2");
        store.saveItem(item);
        QTRY_VERIFY(store.isItemAcked(item.id));
        QVERIFY(!store.isItemDirty(item.id));
        QVERIFY(http.methodsSeen.contains(QStringLiteral("POST /api/collections/trip_items/records")));
        QVERIFY(!http.methodsSeen.contains(
            QStringLiteral("PATCH /api/collections/trip_items/records/unacked00000001")));
    }

    // Reopen from disk and confirm acked ledger survived persistence.
    TravelItemStore reopened;
    reopened.setStoragePath(path);
    QVERIFY(reopened.isItemAcked(QStringLiteral("unacked00000001")));
    QVERIFY(!reopened.isItemDirty(QStringLiteral("unacked00000001")));

    qunsetenv("TP_SCOPE_ID");
    qunsetenv("TP_TRAVEL_SYNC_URL");
}

void TstTravelItemStore::testOfflineDeleteTombstoneFlushesOnRefreshAndRemoteDeletePrunesAcked()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), QStringLiteral("/api/collections/trip_items/records"),
                200, QByteArrayLiteral("{}"));
    http.script(QStringLiteral("DELETE"),
                QStringLiteral("/api/collections/trip_items/records/tombstone000001"),
                503, QByteArrayLiteral("{}"));

    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());
    qputenv("TP_SCOPE_ID", "scope-del-1");
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("tombstone_items.json"));

    TravelItemStore store;
    store.setStoragePath(path);
    store.clear();

    TravelItem localDel;
    localDel.id = QStringLiteral("tombstone000001");
    localDel.scope = QStringLiteral("scope-del-1");
    localDel.date = QStringLiteral("2026-09-23");
    localDel.title = QStringLiteral("Delete Me Offline");
    store.saveItem(localDel);
    QTRY_VERIFY(store.isItemAcked(localDel.id));

    TravelItem remoteDel;
    remoteDel.id = QStringLiteral("remotedel000001");
    remoteDel.scope = QStringLiteral("scope-del-1");
    remoteDel.date = QStringLiteral("2026-09-23");
    remoteDel.title = QStringLiteral("Deleted On Another Device");
    store.saveItem(remoteDel);
    QTRY_VERIFY(store.isItemAcked(remoteDel.id));

    // Delete localDel while server returns 503 -> tombstone persists.
    store.removeItem(localDel.id);
    QTRY_VERIFY(http.methodsSeen.contains(
        QStringLiteral("DELETE /api/collections/trip_items/records/tombstone000001")));
    QVERIFY(store.isItemTombstoned(localDel.id));

    // Reconnect: server still lists tombstone000001 (until DELETE lands), omits remotedel000001.
    QJsonObject staleServerRow;
    staleServerRow.insert(QStringLiteral("id"), localDel.id);
    staleServerRow.insert(QStringLiteral("trip"), QStringLiteral("escape-2026"));
    staleServerRow.insert(QStringLiteral("item_type"), QStringLiteral("flight"));
    staleServerRow.insert(QStringLiteral("date"), QStringLiteral("2026-09-23"));
    staleServerRow.insert(QStringLiteral("title"), QStringLiteral("Should Not Resurrect"));
    http.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trip_items/records"),
                200, QJsonDocument(QJsonObject{{QStringLiteral("items"), QJsonArray{staleServerRow}}})
                         .toJson(QJsonDocument::Compact));
    http.script(QStringLiteral("DELETE"),
                QStringLiteral("/api/collections/trip_items/records/tombstone000001"),
                204, QByteArray());

    http.methodsSeen.clear();
    store.refreshRemote();
    QTRY_VERIFY(!store.isSyncing());
    // Tombstoned item did NOT resurrect, and pending DELETE flushed cleanly on reconnect.
    QVERIFY(store.findItem(localDel.id).id.isEmpty());
    QTRY_VERIFY(!store.isItemTombstoned(localDel.id));
    QVERIFY(http.methodsSeen.contains(
        QStringLiteral("DELETE /api/collections/trip_items/records/tombstone000001")));
    // Remotely deleted acked item was pruned locally.
    QVERIFY(store.findItem(remoteDel.id).id.isEmpty());

    qunsetenv("TP_SCOPE_ID");
    qunsetenv("TP_TRAVEL_SYNC_URL");
}

void TstTravelItemStore::newBookingOnColdDayCacheUsesOpenTripScope()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    const QString recordsPath = QStringLiteral("/api/collections/trip_items/records");
    http.script(QStringLiteral("GET"), recordsPath, 200, QByteArrayLiteral("{\"items\":[]}"));
    http.script(QStringLiteral("POST"), recordsPath, 200, QByteArrayLiteral("{}"));

    qunsetenv("TP_SCOPE_ID");
    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString cacheRoot = dir.filePath(QStringLiteral("cold-days"));
    QVERIFY(QDir().mkpath(cacheRoot));

    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("trip_scope_items.json")));
    store.clear();
    store.setIdentityCacheRoot(cacheRoot);
    const QString openTripId = QStringLiteral("trp_shared_trip_1");
    store.setActiveTripId(openTripId);
    store.setTripScopeResolver([openTripId](const QString &tripId) {
        return tripId == openTripId ? QStringLiteral("scope-shared-trip") : QString();
    });

    auto postedWithScope = [&](const QString &title, const QString &scope) {
        const QString titleNeedle = QStringLiteral("\"title\":\"") + title + QStringLiteral("\"");
        const QString scopeNeedle = QStringLiteral("\"scope\":\"") + scope + QStringLiteral("\"");
        for (const QByteArray &raw : http.rawRequests) {
            const QString text = QString::fromUtf8(raw);
            if (!text.startsWith(QStringLiteral("POST ")))
                continue;
            if (!text.contains(recordsPath))
                continue;
            if (text.contains(titleNeedle) && text.contains(scopeNeedle))
                return true;
        }
        return false;
    };

    TravelItem sharedBooking;
    sharedBooking.itemType = QStringLiteral("hotel");
    sharedBooking.date = QStringLiteral("2026-09-23");
    sharedBooking.title = QStringLiteral("Shared trip booking");
    QVERIFY(sharedBooking.scope.isEmpty());
    store.saveItem(sharedBooking);
    QTRY_VERIFY_WITH_TIMEOUT(
        postedWithScope(QStringLiteral("Shared trip booking"), QStringLiteral("scope-shared-trip")),
        5000);

    TravelItem personalBooking;
    personalBooking.itemType = QStringLiteral("hotel");
    personalBooking.date = QStringLiteral("2026-09-23");
    personalBooking.title = QStringLiteral("Personal booking");
    personalBooking.scope = QStringLiteral("scope-personal-explicit");
    store.saveItem(personalBooking);
    QTRY_VERIFY_WITH_TIMEOUT(
        postedWithScope(QStringLiteral("Personal booking"), QStringLiteral("scope-personal-explicit")),
        5000);
    for (const QByteArray &raw : http.rawRequests) {
        const QString text = QString::fromUtf8(raw);
        if (!text.startsWith(QStringLiteral("POST ")))
            continue;
        if (!text.contains(QStringLiteral("\"title\":\"Personal booking\"")))
            continue;
        QVERIFY(!text.contains(QStringLiteral("\"scope\":\"scope-shared-trip\"")));
    }

    qunsetenv("TP_TRAVEL_SYNC_URL");
}

void TstTravelItemStore::remoteDeleteHoldsDirtyAckedBookingInContestedSheet()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    const QString recordsPath = QStringLiteral("/api/collections/trip_items/records");
    http.script(QStringLiteral("POST"), recordsPath, 200, QByteArrayLiteral("{}"));
    http.script(QStringLiteral("PATCH"),
                recordsPath + QStringLiteral("/bookdrt00000001"),
                503, QByteArrayLiteral("{\"message\":\"offline\"}"));
    http.script(QStringLiteral("GET"), recordsPath, 200,
                QByteArrayLiteral("{\"items\":[]}"));

    qputenv("TP_TRAVEL_SYNC_URL", http.baseUrl().toString().toUtf8());
    qputenv("TP_SCOPE_ID", "scope-del-conflict");

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    TravelItemStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("items.json")));
    store.clear();

    TravelItem item;
    item.id = QStringLiteral("bookdrt00000001");
    item.scope = QStringLiteral("scope-del-conflict");
    item.itemType = QStringLiteral("hotel");
    item.date = QStringLiteral("2026-09-23");
    item.title = QStringLiteral("Initial Booking");
    store.saveItem(item);
    QTRY_VERIFY(store.isItemAcked(item.id));
    QVERIFY(!store.isItemDirty(item.id));

    // Offline edit while the server is unreachable: acked + dirty.
    QSignalSpy failSpy(&store, &TravelItemStore::syncFailed);
    item.title = QStringLiteral("Edited Offline Booking");
    store.saveItem(item);
    QTRY_VERIFY(failSpy.count() >= 1);
    QVERIFY(store.isItemAcked(item.id));
    QVERIFY(store.isItemDirty(item.id));

    ContestedSheetModel sheet;
    ContestedSheetModel::install(&sheet);
    struct SheetGuard {
        ~SheetGuard() { ContestedSheetModel::install(nullptr); }
    } guard;

    // Remote no longer lists the booking: server deleted it.
    http.methodsSeen.clear();
    http.rawRequests.clear();
    store.refreshRemote();
    QTRY_VERIFY(!store.isSyncing());

    QCOMPARE(store.findItem(item.id).title, QStringLiteral("Edited Offline Booking"));
    QVERIFY(store.isItemAcked(item.id));
    QVERIFY(store.isItemDirty(item.id));
    QVERIFY(sheet.hasContest());
    QVERIFY(sheet.contestedFields().contains(QStringLiteral("__deleted")));
    const QVariantList versions = sheet.versions(QStringLiteral("__deleted"));
    QCOMPARE(versions.size(), 2);
    bool sawLocalFalse = false;
    bool sawRemoteTrue = false;
    for (const QVariant &v : versions) {
        const bool value = v.toMap().value(QStringLiteral("value")).toBool();
        if (!value)
            sawLocalFalse = true;
        else
            sawRemoteTrue = true;
    }
    QVERIFY(sawLocalFalse);
    QVERIFY(sawRemoteTrue);
    for (const QString &seen : http.methodsSeen) {
        QVERIFY2(!seen.startsWith(QStringLiteral("POST ")), qPrintable(seen));
        QVERIFY2(!seen.startsWith(QStringLiteral("PATCH ")), qPrintable(seen));
    }

    // A second pull of the same deleted row does not re-report or unhold the push.
    QSignalSpy contestedSpy(&sheet, &ContestedSheetModel::contestedFieldsChanged);
    http.methodsSeen.clear();
    store.refreshRemote();
    QTRY_VERIFY(!store.isSyncing());
    QCOMPARE(contestedSpy.count(), 0);
    for (const QString &seen : http.methodsSeen) {
        QVERIFY2(!seen.startsWith(QStringLiteral("POST ")), qPrintable(seen));
        QVERIFY2(!seen.startsWith(QStringLiteral("PATCH ")), qPrintable(seen));
    }

    qunsetenv("TP_SCOPE_ID");
    qunsetenv("TP_TRAVEL_SYNC_URL");
}

void TstTravelItemStore::testPerUserScopeIdIsolatesLocalStorageFiles()
{
    TravelItemStore store;
    store.setScopeId(QStringLiteral("scope_user_alpha"));
    store.clear();

    TravelItem alpha;
    alpha.id = QStringLiteral("alpha0000000001");
    alpha.date = QStringLiteral("2026-09-23");
    alpha.title = QStringLiteral("Alpha Flight");
    store.saveItem(alpha);
    QCOMPARE(store.findItem(alpha.id).title, QStringLiteral("Alpha Flight"));

    store.setScopeId(QStringLiteral("scope_user_beta"));
    store.clear();
    QVERIFY(store.findItem(alpha.id).id.isEmpty());

    store.setScopeId(QStringLiteral("scope_user_alpha"));
    QCOMPARE(store.findItem(alpha.id).title, QStringLiteral("Alpha Flight"));
    store.clear();
}

QTEST_MAIN(TstTravelItemStore)
#include "tst_travel_item_store.moc"
