#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QTimeZone>

#include "DayCursor.h"

// The selected day of a loaded calendar: where "live" lands, where Back and
// Next stop, and what a date or an index that is off the list does.
class TstDayCursor : public QObject
{
    Q_OBJECT

private slots:
    void theLiveDateWinsWhenItIsOnTheCalendar();
    void todayIsUsedWhenTheLiveDateIsNotOnTheCalendar();
    void beforeTheTripSelectsTheFirstDayAndAfterItTheLast();
    void anEmptyCalendarSelectsTheFirstSlot();
    void anIndexIsClampedIntoTheList();
    void selectingADateMovesTheCursorOnlyForADayOnTheCalendar();
    void previousAndNextStopAtTheEnds();
    void selectLiveMovesToTheLiveDay();

private:
    static QVector<TripData> days()
    {
        QVector<TripData> out;
        for (int i = 0; i < 3; ++i) {
            TripData day;
            day.date = QDate(2026, 9, 27 + i);
            out.append(day);
        }
        return out;
    }
    static FixedClock on(QDate date)
    {
        return FixedClock(QDateTime(date, QTime(12, 0), QTimeZone::UTC));
    }
};

void TstDayCursor::theLiveDateWinsWhenItIsOnTheCalendar()
{
    QCOMPARE(DayCursor::indexOfLiveDate(days(), QDate(2026, 9, 28), on(QDate(2026, 9, 29))), 1);
}

void TstDayCursor::todayIsUsedWhenTheLiveDateIsNotOnTheCalendar()
{
    QCOMPARE(DayCursor::indexOfLiveDate(days(), QDate(), on(QDate(2026, 9, 29))), 2);
    QCOMPARE(DayCursor::indexOfLiveDate(days(), QDate(2026, 1, 1), on(QDate(2026, 9, 27))), 0);
}

void TstDayCursor::beforeTheTripSelectsTheFirstDayAndAfterItTheLast()
{
    QCOMPARE(DayCursor::indexOfLiveDate(days(), QDate(), on(QDate(2026, 8, 1))), 0);
    QCOMPARE(DayCursor::indexOfLiveDate(days(), QDate(), on(QDate(2026, 12, 1))), 2);
}

void TstDayCursor::anEmptyCalendarSelectsTheFirstSlot()
{
    QCOMPARE(DayCursor::indexOfLiveDate({}, QDate(), on(QDate(2026, 9, 28))), 0);
}

void TstDayCursor::anIndexIsClampedIntoTheList()
{
    QCOMPARE(DayCursor::clamped(1, 3), 1);
    QCOMPARE(DayCursor::clamped(-4, 3), 0);
    QCOMPARE(DayCursor::clamped(9, 3), 2);
    QCOMPARE(DayCursor::clamped(2, 0), 0);
    QCOMPARE(DayCursor::clamped(2, -1), 0);
}

void TstDayCursor::selectingADateMovesTheCursorOnlyForADayOnTheCalendar()
{
    DayCursor cursor;
    QVERIFY(cursor.selectDate(days(), QDate(2026, 9, 29)));
    QCOMPARE(cursor.index(), 2);
    QVERIFY(!cursor.selectDate(days(), QDate(2026, 10, 15)));
    QVERIFY(!cursor.selectDate(days(), QDate()));
    QCOMPARE(cursor.index(), 2);
}

void TstDayCursor::previousAndNextStopAtTheEnds()
{
    DayCursor cursor;
    QVERIFY(!cursor.canGoPrev());
    QVERIFY(!cursor.selectPrev(3));
    QVERIFY(cursor.canGoNext(3));
    QVERIFY(cursor.selectNext(3));
    QVERIFY(cursor.selectNext(3));
    QCOMPARE(cursor.index(), 2);
    QVERIFY(!cursor.canGoNext(3));
    QVERIFY(!cursor.selectNext(3));
    QVERIFY(cursor.selectPrev(3));
    QCOMPARE(cursor.index(), 1);
    QVERIFY(!cursor.selectPrev(0));
}

void TstDayCursor::selectLiveMovesToTheLiveDay()
{
    DayCursor cursor;
    cursor.setIndex(2);
    QVERIFY(cursor.selectLive(days(), QDate(2026, 9, 27), on(QDate(2026, 9, 29))));
    QCOMPARE(cursor.index(), 0);
    QVERIFY(cursor.isLiveDay(days(), QDate(2026, 9, 27)));
    QVERIFY(!cursor.isLiveDay(days(), QDate(2026, 9, 28)));
}

QTEST_MAIN(TstDayCursor)
#include "tst_day_cursor.moc"