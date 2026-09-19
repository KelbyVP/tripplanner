#include "TpNoModalDialogs.h"

#include <QtTest>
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

QTEST_MAIN(TstTravelItemStore)
#include "tst_travel_item_store.moc"
