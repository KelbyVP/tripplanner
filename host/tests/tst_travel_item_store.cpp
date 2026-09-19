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
