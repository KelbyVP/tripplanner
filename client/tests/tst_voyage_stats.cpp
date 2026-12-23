#include <QtTest>
#include "fake/FakeTripRepository.h"
#include "memories/MemoriesViewModel.h"
#include "memories/VoyageStatsService.h"
#include "support/EscapeDays.h"

class TstVoyageStats : public QObject
{
    Q_OBJECT

private slots:
    void testEmptyDays();
    void test17DayEscapeSchedule();
    void testSinglePort();
    void testInternationalWatersAndOvernightPort();
    void testRoadTripDriveAndRestItinerary();
};

namespace {
QVector<DayRow> escapeDays()
{
    return tptest::escapeDays();
}

DayRow makeDay(const QDate &date, const QString &kind, const QString &portName, const QString &country)
{
    DayRow row;
    row.date = date;
    row.kind = kind;
    row.portName = portName;
    row.country = country;
    return row;
}

} // namespace

void TstVoyageStats::testEmptyDays()
{
    VoyageStatsService service;
    VoyageStats stats = service.calculateStats({});

    QCOMPARE(stats.voyageDurationDays, 0);
    QCOMPARE(stats.portDaysCount, 0);
    QCOMPARE(stats.seaDaysCount, 0);
    QCOMPARE(stats.driveDaysCount, 0);
    QCOMPARE(stats.restDaysCount, 0);
    QVERIFY(!stats.isLandTrip);
    QCOMPARE(stats.uniqueCountriesCount, 0);
    QCOMPARE(stats.totalDistanceNauticalMiles, 0);
    QCOMPARE(stats.totalDistanceKilometers, 0);
    QVERIFY(stats.mostWesternPort.isEmpty());
    QVERIFY(stats.mostEasternPort.isEmpty());
}

void TstVoyageStats::test17DayEscapeSchedule()
{
    VoyageStatsService service;
    VoyageStats stats = service.calculateStats(escapeDays());

    QCOMPARE(stats.voyageDurationDays, 17);
    QCOMPARE(stats.portDaysCount, 9);
    QCOMPARE(stats.seaDaysCount, 6);
    QVERIFY(!stats.isLandTrip);
    QCOMPARE(stats.uniqueCountriesCount, 5); // USA, Canada, Portugal, UK territory, Spain
    QVERIFY(stats.totalDistanceNauticalMiles > 3000);
    QCOMPARE(stats.mostWesternPort, QStringLiteral("New York"));
    QCOMPARE(stats.mostEasternPort, QStringLiteral("Palma de Mallorca"));
}

void TstVoyageStats::testSinglePort()
{
    VoyageStatsService service;
    QVector<DayRow> days = {
        makeDay(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"), QStringLiteral("Canada"))
    };
    VoyageStats stats = service.calculateStats(days);

    QCOMPARE(stats.voyageDurationDays, 1);
    QCOMPARE(stats.portDaysCount, 1);
    QCOMPARE(stats.seaDaysCount, 0);
    QVERIFY(!stats.isLandTrip);
    QCOMPARE(stats.uniqueCountriesCount, 1);
    QCOMPARE(stats.totalDistanceNauticalMiles, 0);
    QCOMPARE(stats.mostWesternPort, QStringLiteral("Halifax"));
    QCOMPARE(stats.mostEasternPort, QStringLiteral("Halifax"));
}

void TstVoyageStats::testInternationalWatersAndOvernightPort()
{
    VoyageStatsService service;
    QVector<DayRow> days = {
        makeDay(QDate(2026, 9, 1), "port", "Funchal", "Portugal"),
        makeDay(QDate(2026, 9, 2), "port", "Funchal", "Portugal"), // Same port (overnight)
        makeDay(QDate(2026, 9, 3), "sea", "Atlantic", "International waters"), // International waters
        makeDay(QDate(2026, 9, 4), "port", "Unknown Port", "Country") // Unknown coord
    };
    VoyageStats stats = service.calculateStats(days);
    QCOMPARE(stats.uniqueCountriesCount, 2); // Portugal, Country (not International waters)
    QCOMPARE(stats.totalDistanceNauticalMiles, 0); // 0 nautical miles added since same port and sea/unknown
}

void TstVoyageStats::testRoadTripDriveAndRestItinerary()
{
    VoyageStatsService service;
    QVector<DayRow> roadDays = {
        makeDay(QDate(2027, 5, 10), QStringLiteral("drive"), QStringLiteral("I-90 west"), QStringLiteral("USA")),
        makeDay(QDate(2027, 5, 11), QStringLiteral("drive"), QStringLiteral("Billings"), QStringLiteral("USA")),
        makeDay(QDate(2027, 5, 12), QStringLiteral("rest"), QStringLiteral("Bozeman"), QStringLiteral("USA")),
        makeDay(QDate(2027, 5, 13), QStringLiteral("drive"), QStringLiteral("Highway 3"), QStringLiteral("Canada")),
        makeDay(QDate(2027, 5, 14), QStringLiteral("rest"), QStringLiteral("Banff"), QStringLiteral("Canada")),
        makeDay(QDate(2027, 5, 15), QStringLiteral("drive"), QStringLiteral("Vancouver"), QStringLiteral("Canada")),
    };

    const VoyageStats stats = service.calculateStats(roadDays);
    QVERIFY(stats.isLandTrip);
    QCOMPARE(stats.voyageDurationDays, 6);
    QCOMPARE(stats.driveDaysCount, 4);
    QCOMPARE(stats.restDaysCount, 2);
    QCOMPARE(stats.portDaysCount, 0);
    QCOMPARE(stats.seaDaysCount, 0);
    QCOMPARE(stats.uniqueCountriesCount, 2);
    QVERIFY(stats.totalDistanceKilometers > 2000);
    QCOMPARE(stats.mostWesternPort, QStringLiteral("Vancouver"));
    QCOMPARE(stats.mostEasternPort, QStringLiteral("I-90 west"));

    FakeTripRepository repo;
    repo.setDayRows(roadDays);
    MemoriesViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    QVERIFY(vm.voyageStatsAvailable());
    QVERIFY(vm.voyageDistanceLine().endsWith(QStringLiteral(" km")));
    QCOMPARE(vm.voyagePortSeaLine(), QStringLiteral("4 drive \u00B7 2 rest"));
    QCOMPARE(vm.voyageCountriesLine(), QStringLiteral("2"));
    QCOMPARE(vm.voyageDurationLine(), QStringLiteral("6 days"));
    QCOMPARE(vm.voyageSpanLine(), QStringLiteral("Vancouver \u2192 I-90 west"));
}

QTEST_MAIN(TstVoyageStats)
#include "tst_voyage_stats.moc"
