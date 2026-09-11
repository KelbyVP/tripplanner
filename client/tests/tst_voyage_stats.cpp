#include <QtTest>
#include "memories/VoyageStatsService.h"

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
DayRow makeDay(const QDate &date, const QString &kind, const QString &portName, const QString &country)
{
    DayRow row;
    row.date = date;
    row.kind = kind;
    row.portName = portName;
    row.country = country;
    return row;
}

QVector<DayRow> escapeDays()
{
    return {
        makeDay(QDate(2026, 9, 26), QStringLiteral("embark"), QStringLiteral("New York"), QStringLiteral("USA")),
        makeDay(QDate(2026, 9, 27), QStringLiteral("sea"), QStringLiteral("Atlantic"), QString()),
        makeDay(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"), QStringLiteral("Canada")),
        makeDay(QDate(2026, 9, 29), QStringLiteral("port"), QStringLiteral("Sydney NS"), QStringLiteral("Canada")),
        makeDay(QDate(2026, 9, 30), QStringLiteral("sea"), QStringLiteral("Atlantic crossing"), QString()),
        makeDay(QDate(2026, 10, 1), QStringLiteral("sea"), QStringLiteral("Atlantic crossing"), QString()),
        makeDay(QDate(2026, 10, 2), QStringLiteral("sea"), QStringLiteral("Atlantic crossing"), QString()),
        makeDay(QDate(2026, 10, 3), QStringLiteral("sea"), QStringLiteral("Atlantic crossing"), QString()),
        makeDay(QDate(2026, 10, 4), QStringLiteral("port"), QStringLiteral("Ponta Delgada"), QStringLiteral("Portugal")),
        makeDay(QDate(2026, 10, 5), QStringLiteral("sea"), QString(), QString()),
        makeDay(QDate(2026, 10, 6), QStringLiteral("port"), QStringLiteral("Madeira"), QStringLiteral("Portugal")),
        makeDay(QDate(2026, 10, 7), QStringLiteral("port"), QStringLiteral("Gibraltar"), QStringLiteral("UK territory")),
        makeDay(QDate(2026, 10, 8), QStringLiteral("port"), QStringLiteral("Motril"), QStringLiteral("Spain")),
        makeDay(QDate(2026, 10, 9), QStringLiteral("port"), QStringLiteral("Melilla"), QStringLiteral("Spain")),
        makeDay(QDate(2026, 10, 10), QStringLiteral("port"), QStringLiteral("Ibiza"), QStringLiteral("Spain")),
        makeDay(QDate(2026, 10, 11), QStringLiteral("port"), QStringLiteral("Palma de Mallorca"), QStringLiteral("Spain")),
        makeDay(QDate(2026, 10, 12), QStringLiteral("disembark"), QStringLiteral("Barcelona"), QStringLiteral("Spain")),
    };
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
