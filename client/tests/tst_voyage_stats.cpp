#include <QtTest>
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
    QCOMPARE(stats.uniqueCountriesCount, 0);
    QCOMPARE(stats.totalDistanceNauticalMiles, 0);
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

QTEST_APPLESS_MAIN(TstVoyageStats)
#include "tst_voyage_stats.moc"
