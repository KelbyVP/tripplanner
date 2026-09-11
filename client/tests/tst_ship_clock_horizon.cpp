#include <QtTest>
#include "ShipClockHorizonService.h"

class tst_ShipClockHorizon : public QObject
{
    Q_OBJECT

private slots:
    void test17DayEscapeSchedule();
    void testNoChangeDays();
    void testBoundaryAndEmptyDays();
    void testMultiHourChanges();
    void testTripRepositoryOverload();
};

void tst_ShipClockHorizon::test17DayEscapeSchedule()
{
    QVector<DayRow> days;
    QDate start(2026, 11, 1); // 17-day Escape schedule Atlantic crossing

    // Days 1-5: No offset changes (0 offset)
    for (int i = 0; i < 5; ++i) {
        DayRow day;
        day.date = start.addDays(i);
        day.segmentTimeOffsetMin = 0;
        days.append(day);
    }
    
    // Day 6: Cross time zone, fall back 1 hour
    DayRow day6;
    day6.date = start.addDays(5);
    day6.segmentTimeOffsetMin = -60;
    days.append(day6);
    
    // Day 7: Fall back 1 more hour
    DayRow day7;
    day7.date = start.addDays(6);
    day7.segmentTimeOffsetMin = -120;
    days.append(day7);
    
    // Days 8-17: Constant offset
    for (int i = 7; i < 17; ++i) {
        DayRow day;
        day.date = start.addDays(i);
        day.segmentTimeOffsetMin = -120;
        days.append(day);
    }

    // Check tonight for Day 5 (transition from day5 (idx 4) to day6 (idx 5))
    ClockChangeAdvisory adv1 = ShipClockHorizonService::checkTonight(days, start.addDays(4));
    QCOMPARE(adv1.deltaMinutes, -60);
    QCOMPARE(adv1.message, QString("Clocks fall back 1 hour tonight at 02:00"));

    // Check tonight for Day 6 (transition from day6 (idx 5) to day7 (idx 6))
    ClockChangeAdvisory adv2 = ShipClockHorizonService::checkTonight(days, start.addDays(5));
    QCOMPARE(adv2.deltaMinutes, -60);
    QCOMPARE(adv2.message, QString("Clocks fall back 1 hour tonight at 02:00"));

    // Check tonight for Day 10 (no change)
    ClockChangeAdvisory adv3 = ShipClockHorizonService::checkTonight(days, start.addDays(9));
    QCOMPARE(adv3.deltaMinutes, 0);
    QCOMPARE(adv3.message, QString("No clock change tonight"));

    // Check all changes
    QVector<ClockChangeAdvisory> allChanges = ShipClockHorizonService::allChanges(days);
    QCOMPARE(allChanges.size(), 2);
    QCOMPARE(allChanges[0].deltaMinutes, -60);
    QCOMPARE(allChanges[0].date, start.addDays(4));
    QCOMPARE(allChanges[1].deltaMinutes, -60);
    QCOMPARE(allChanges[1].date, start.addDays(5));
}

void tst_ShipClockHorizon::testNoChangeDays()
{
    QVector<DayRow> days;
    QDate start(2026, 8, 1);

    for (int i = 0; i < 7; ++i) {
        DayRow day;
        day.date = start.addDays(i);
        day.segmentTimeOffsetMin = 120;
        days.append(day);
    }

    ClockChangeAdvisory adv = ShipClockHorizonService::checkTonight(days, start.addDays(3));
    QCOMPARE(adv.deltaMinutes, 0);
    QCOMPARE(adv.message, QString("No clock change tonight"));

    QVector<ClockChangeAdvisory> allChanges = ShipClockHorizonService::allChanges(days);
    QCOMPARE(allChanges.size(), 0);
}

void tst_ShipClockHorizon::testBoundaryAndEmptyDays()
{
    QVector<DayRow> emptyDays;
    ClockChangeAdvisory adv1 = ShipClockHorizonService::checkTonight(emptyDays, QDate(2026, 1, 1));
    QCOMPARE(adv1.deltaMinutes, 0);

    QVector<DayRow> singleDay;
    DayRow day1;
    day1.date = QDate(2026, 1, 1);
    day1.segmentTimeOffsetMin = 60;
    singleDay.append(day1);

    ClockChangeAdvisory adv2 = ShipClockHorizonService::checkTonight(singleDay, QDate(2026, 1, 1));
    QCOMPARE(adv2.deltaMinutes, 0);

    // Spring forward check
    QVector<DayRow> springDays;
    DayRow sd1;
    sd1.date = QDate(2026, 3, 10);
    sd1.segmentTimeOffsetMin = 0;
    springDays.append(sd1);
    DayRow sd2;
    sd2.date = QDate(2026, 3, 11);
    sd2.segmentTimeOffsetMin = 60;
    springDays.append(sd2);

    ClockChangeAdvisory adv3 = ShipClockHorizonService::checkTonight(springDays, QDate(2026, 3, 10));
    QCOMPARE(adv3.deltaMinutes, 60);
    QCOMPARE(adv3.message, QString("Clocks spring forward 1 hour tonight"));

    // Check last day does not explode
    ClockChangeAdvisory adv4 = ShipClockHorizonService::checkTonight(springDays, QDate(2026, 3, 11));
    QCOMPARE(adv4.deltaMinutes, 0);
    
    // Check day missing optional offsets
    QVector<DayRow> noOffsetDays;
    DayRow nd1;
    nd1.date = QDate(2026, 4, 1);
    noOffsetDays.append(nd1);
    DayRow nd2;
    nd2.date = QDate(2026, 4, 2);
    noOffsetDays.append(nd2);
    
    ClockChangeAdvisory adv5 = ShipClockHorizonService::checkTonight(noOffsetDays, QDate(2026, 4, 1));
    QCOMPARE(adv5.deltaMinutes, 0);
}

void tst_ShipClockHorizon::testMultiHourChanges()
{
    QVector<DayRow> days;
    DayRow d1;
    d1.date = QDate(2026, 5, 1);
    d1.segmentTimeOffsetMin = 0;
    days.append(d1);

    DayRow d2;
    d2.date = QDate(2026, 5, 2);
    d2.segmentTimeOffsetMin = 120; // +2 hours
    days.append(d2);

    DayRow d3;
    d3.date = QDate(2026, 5, 3);
    d3.segmentTimeOffsetMin = -120; // -4 hours from d2
    days.append(d3);

    ClockChangeAdvisory adv1 = ShipClockHorizonService::checkTonight(days, QDate(2026, 5, 1));
    QCOMPARE(adv1.deltaMinutes, 120);
    QCOMPARE(adv1.message, QString("Clocks spring forward 2 hours tonight"));

    ClockChangeAdvisory adv2 = ShipClockHorizonService::checkTonight(days, QDate(2026, 5, 2));
    QCOMPARE(adv2.deltaMinutes, -240);
    QCOMPARE(adv2.message, QString("Clocks fall back 4 hours tonight at 02:00"));
}

#include "fake/FakeTripRepository.h"

void tst_ShipClockHorizon::testTripRepositoryOverload()
{
    FakeTripRepository emptyRepo;
    ClockChangeAdvisory advEmpty = ShipClockHorizonService::checkTonight(emptyRepo);
    QCOMPARE(advEmpty.deltaMinutes, 0);
    QCOMPARE(advEmpty.message, QString("No clock change tonight"));

    FakeTripRepository repo;
    QVector<DayRow> days;
    DayRow d1;
    d1.date = QDate(2026, 6, 1);
    d1.segmentTimeOffsetMin = 0;
    days.append(d1);

    DayRow d2;
    d2.date = QDate(2026, 6, 2);
    d2.segmentTimeOffsetMin = 60;
    days.append(d2);

    repo.setDayRows(days);
    TripData visible;
    visible.date = QDate(2026, 6, 1);
    repo.setVisible(visible);

    ClockChangeAdvisory advRepo = ShipClockHorizonService::checkTonight(repo);
    QCOMPARE(advRepo.deltaMinutes, 60);
    QCOMPARE(advRepo.message, QString("Clocks spring forward 1 hour tonight"));
}

QTEST_MAIN(tst_ShipClockHorizon)
#include "tst_ship_clock_horizon.moc"
