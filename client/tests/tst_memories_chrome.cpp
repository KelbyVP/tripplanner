#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QLocale>
#include <QRegularExpression>

#include "fake/FakeCaptureIndex.h"
#include "fake/FakeTripRepository.h"
#include "memories/MemoriesViewModel.h"
#include "memories/VoyageStatsService.h"

class TstMemoriesChrome : public QObject
{
    Q_OBJECT

private slots:
    void emptyLineIsTwoWords();
    void noPercentageStrings();
    void voyageStatsHiddenWithoutRepository();
    void voyageStatsHiddenWithEmptyDays();
    void voyageStatsLinesPaintTheSeventeenDayVoyage();
    void voyageDistanceLineIsDashWhenDistanceIsZero();
    void voyageSpanLineClearsForASinglePort();
    void voyageStatsRecomputeWhenTheRepositoryChanges();
    void voyageStatsVanishWhenTheRepositoryLeaves();
    void voyageHeaderAndMetricLabels();
    void driveOfferControlsAreBinds();
};

namespace {

int words(const QString &text)
{
    if (text.trimmed().isEmpty())
        return 0;
    return text.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts).size();
}

DayRow makeDay(const QDate &date, const QString &kind, const QString &portName,
               const QString &country)
{
    DayRow row;
    row.date = date;
    row.kind = kind;
    row.portName = portName;
    row.country = country;
    return row;
}

// The 17-day Escape itinerary VoyageStatsService is verified against
// (tst_voyage_stats.cpp): 9 port days, 6 sea days, 5 countries, >3000 nm.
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

void TstMemoriesChrome::emptyLineIsTwoWords()
{
    MemoriesViewModel vm(nullptr);
    QCOMPARE(words(vm.emptyLine()), 2);
    QCOMPARE(words(vm.keepLabel()) + words(vm.trashAction()) + words(vm.confirmLabel()), 3);
}

void TstMemoriesChrome::noPercentageStrings()
{
    MemoriesViewModel vm(nullptr);
    QVERIFY(!vm.emptyLine().contains(QLatin1Char('%')));
    QVERIFY(!vm.bannerLine().contains(QLatin1Char('%')));
    QVERIFY(!vm.shareDayLabel().contains(QLatin1Char('%')));
    QVERIFY(!vm.confidenceWord().contains(QLatin1Char('%')));
    QVERIFY(!vm.shareDayBlockedLine().contains(QLatin1Char('%')));
}

void TstMemoriesChrome::voyageStatsHiddenWithoutRepository()
{
    MemoriesViewModel vm(nullptr);
    QVERIFY(!vm.voyageStatsAvailable());
    QVERIFY(vm.voyageDistanceLine().isEmpty());
    QVERIFY(vm.voyageCountriesLine().isEmpty());
    QVERIFY(vm.voyageDurationLine().isEmpty());
    QVERIFY(vm.voyagePortSeaLine().isEmpty());
    QVERIFY(vm.voyageSpanLine().isEmpty());
}

void TstMemoriesChrome::voyageStatsHiddenWithEmptyDays()
{
    FakeTripRepository fake;
    MemoriesViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QVERIFY(!vm.voyageStatsAvailable());
    QVERIFY(vm.voyageDistanceLine().isEmpty());
    QVERIFY(vm.voyageCountriesLine().isEmpty());
    QVERIFY(vm.voyageDurationLine().isEmpty());
    QVERIFY(vm.voyagePortSeaLine().isEmpty());
    QVERIFY(vm.voyageSpanLine().isEmpty());
}

void TstMemoriesChrome::voyageStatsLinesPaintTheSeventeenDayVoyage()
{
    QVector<DayRow> days = escapeDays();
    FakeTripRepository fake;
    fake.setDayRows(days);
    MemoriesViewModel vm(nullptr);
    vm.setTripRepository(&fake);

    QVERIFY(vm.voyageStatsAvailable());
    VoyageStatsService service;
    const VoyageStats stats = service.calculateStats(days);
    QVERIFY(stats.totalDistanceNauticalMiles > 3000);
    QCOMPARE(vm.voyageDistanceLine(),
             QStringLiteral("%1 nm").arg(QLocale().toString(stats.totalDistanceNauticalMiles)));
    QCOMPARE(vm.voyageCountriesLine(), QStringLiteral("5"));
    QCOMPARE(vm.voyageDurationLine(), QStringLiteral("17 days"));
    QCOMPARE(vm.voyagePortSeaLine(), QStringLiteral("9 ports \u00B7 6 sea"));
    QCOMPARE(vm.voyageSpanLine(), QStringLiteral("New York \u2192 Palma de Mallorca"));
}

void TstMemoriesChrome::voyageDistanceLineIsDashWhenDistanceIsZero()
{
    // One port day with no leg behind it: the trip is real (one day), so the
    // card stays, but there is no distance to claim and no east-west span.
    QVector<DayRow> days = {
        makeDay(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"), QStringLiteral("Canada")),
    };
    FakeTripRepository fake;
    fake.setDayRows(days);
    MemoriesViewModel vm(nullptr);
    vm.setTripRepository(&fake);

    QVERIFY(vm.voyageStatsAvailable());
    QCOMPARE(vm.voyageDistanceLine(), QStringLiteral("\u2014"));
    QCOMPARE(vm.voyageCountriesLine(), QStringLiteral("1"));
    QCOMPARE(vm.voyageDurationLine(), QStringLiteral("1 days"));
    QCOMPARE(vm.voyagePortSeaLine(), QStringLiteral("1 ports \u00B7 0 sea"));
    QVERIFY(vm.voyageSpanLine().isEmpty());
}

void TstMemoriesChrome::voyageSpanLineClearsForASinglePort()
{
    // Known coordinates twice over: the distance stays zero and the two
    // extremes are the same port, so the span names no direction.
    QVector<DayRow> days = {
        makeDay(QDate(2026, 10, 6), QStringLiteral("port"), QStringLiteral("Madeira"), QStringLiteral("Portugal")),
        makeDay(QDate(2026, 10, 7), QStringLiteral("port"), QStringLiteral("Madeira"), QStringLiteral("Portugal")),
    };
    FakeTripRepository fake;
    fake.setDayRows(days);
    MemoriesViewModel vm(nullptr);
    vm.setTripRepository(&fake);

    QVERIFY(vm.voyageStatsAvailable());
    QCOMPARE(vm.voyageDistanceLine(), QStringLiteral("\u2014"));
    QVERIFY(vm.voyageSpanLine().isEmpty());
}

void TstMemoriesChrome::voyageStatsRecomputeWhenTheRepositoryChanges()
{
    QVector<DayRow> oneDay = {
        makeDay(QDate(2026, 9, 28), QStringLiteral("port"), QStringLiteral("Halifax"), QStringLiteral("Canada")),
    };
    FakeTripRepository fake;
    fake.setDayRows(oneDay);
    MemoriesViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QVERIFY(vm.voyageStatsAvailable());
    QCOMPARE(vm.voyageDurationLine(), QStringLiteral("1 days"));

    QSignalSpy changed(&vm, &MemoriesViewModel::voyageStatsChanged);
    fake.setDayRows(escapeDays());
    fake.emitChanged();

    QCOMPARE(vm.voyageDurationLine(), QStringLiteral("17 days"));
    QCOMPARE(vm.voyageSpanLine(), QStringLiteral("New York \u2192 Palma de Mallorca"));
    QVERIFY(changed.count() >= 1);
}

void TstMemoriesChrome::voyageStatsVanishWhenTheRepositoryLeaves()
{
    FakeTripRepository fake;
    fake.setDayRows(escapeDays());
    MemoriesViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QVERIFY(vm.voyageStatsAvailable());

    vm.setTripRepository(nullptr);
    QVERIFY(!vm.voyageStatsAvailable());
    QVERIFY(vm.voyageDistanceLine().isEmpty());
    QVERIFY(vm.voyageSpanLine().isEmpty());
}

void TstMemoriesChrome::voyageHeaderAndMetricLabels()
{
    MemoriesViewModel vm(nullptr);
    QCOMPARE(vm.voyageHeaderTitle(), QStringLiteral("Voyage Retrospective"));
    QCOMPARE(vm.metricSailedLabel(), QStringLiteral("Sailed"));
    QCOMPARE(vm.metricCountriesLabel(), QStringLiteral("Countries"));
    QCOMPARE(vm.metricDaysLabel(), QStringLiteral("Transatlantic"));
    QCOMPARE(vm.metricPortsLabel(), QStringLiteral("Calls & Sea"));
}

void TstMemoriesChrome::driveOfferControlsAreBinds()
{
    // Product-spec 14.6. The offer's two controls are ViewModel strings, and
    // one short bind states there is no off-phone copy. Google Photos is not
    // a choice and names no string here. With no plan wired there is no
    // connected answer and no space line.
    MemoriesViewModel vm(nullptr);
    QCOMPARE(vm.connectDriveLabel(), QStringLiteral("Connect Google Drive"));
    QCOMPARE(vm.notNowLabel(), QStringLiteral("Not now"));
    QVERIFY(!vm.noOffPhoneCopyLine().isEmpty());
    QVERIFY(words(vm.noOffPhoneCopyLine()) <= 6);
    QVERIFY(!vm.noOffPhoneCopyLine().contains(QLatin1Char('%')));
    QVERIFY(vm.driveSpaceLine().isEmpty());
    QVERIFY(!vm.driveConnected());
}

QTEST_MAIN(TstMemoriesChrome)
#include "tst_memories_chrome.moc"
