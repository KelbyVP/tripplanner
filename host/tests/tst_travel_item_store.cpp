#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QClipboard>
#include <QGuiApplication>
#include <QSignalSpy>

#include "../TravelItemStore.h"
#include "../TravelItemViewModel.h"

class TstTravelItemStore : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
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
};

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

    // Wait up to 5 seconds for lookup to complete (either via server or fallback)
    QVERIFY(spy.wait(5000));
    QCOMPARE(spy.count(), 1);

    QList<QVariant> arguments = spy.takeFirst();
    bool success = arguments.at(0).toBool();
    QVERIFY(success);

    QVariantMap result = arguments.at(1).toMap();
    QVERIFY(!result.isEmpty());
    QVariantList legs = result.value(QStringLiteral("legs")).toList();
    QVERIFY(legs.size() >= 1);
    QVERIFY(!legs[0].toMap().value(QStringLiteral("departureAirport")).toString().isEmpty());
    QVERIFY(!legs[0].toMap().value(QStringLiteral("arrivalAirport")).toString().isEmpty());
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
    TravelItemViewModel vm;
    QSignalSpy spy(&vm, &TravelItemViewModel::flightLookupCompleted);
    vm.lookupFlight(QStringLiteral(" "), QStringLiteral("1422"));
    QCOMPARE(spy.count(), 1);
    QVERIFY(!spy.at(0).at(0).toBool());
    QCOMPARE(spy.at(0).at(2).toString(), QStringLiteral("Airline and Flight Number are required"));
}

void TstTravelItemStore::testLookupConnectingFallback()
{
    TravelItemViewModel vm;
    QSignalSpy spy(&vm, &TravelItemViewModel::flightLookupCompleted);
    vm.lookupFlight(QStringLiteral("Delta"), QStringLiteral("1423"), QStringLiteral("2026-09-23"));
    QVERIFY(spy.wait(5000));
    const QVariantMap result = spy.at(0).at(1).toMap();
    QCOMPARE(result.value(QStringLiteral("legs")).toList().size(), 2);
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
    TravelItemViewModel vm;
    QVERIFY(vm.itemById(QStringLiteral("missing")).isEmpty());
}

void TstTravelItemStore::testAvailableTravelersAndActiveTraveler()
{
    TravelItemViewModel vm;
    QCOMPARE(vm.availableTravelers().size(), 4);
    vm.setActiveTravelerId(QStringLiteral("jill"));
    QCOMPARE(vm.activeTravelerId(), QStringLiteral("jill"));
}

QTEST_MAIN(TstTravelItemStore)
#include "tst_travel_item_store.moc"
