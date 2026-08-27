// TDD 01 6.4.3, Plane 4 seam: TimeDomain. Two free functions, no QObject, no
// I/O, no device clock, no network. Pure table tests (TDD 01 6.4.12).
//
// What this seam has to prove:
//   parse   zero-padded HH:MM only, no trim, -1 for everything else. The strict
//           reading is deliberate: Brief 05 K12 makes an unpadded "9:00" invalid
//           on the server, so the canonical client parse must not rescue it.
//   format  the K3 twelve-hour table verbatim - no meridiem, no leading hour
//           zero, and an empty string for anything outside 0..1439, so an
//           out-of-range value is never painted as a clock.
//   I3      OccasionMapper holds no second copy of either body; that guard
//           lives in tst_occasion_mapper (host), because kit may not include host.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QStringView>
#include <QTime>
#include <QTimeZone>
#include <QVector>

#include <climits>

#include "TimeDomain.h"

namespace {

/// The K3 twelve-hour table: minutes since ship midnight to the painted clock.
struct FormatRow
{
    int minutes;
    const char *clock;
};

QVector<FormatRow> formatTable()
{
    return QVector<FormatRow>{
        {480, "8:00"},
        {990, "4:30"},
        {957, "3:57"},
        {0, "12:00"},
        {30, "12:30"},
        {719, "11:59"},
        {720, "12:00"},
        {721, "12:01"},
        {1439, "11:59"},
    };
}

} // namespace

class TstTimeDomain : public QObject
{
    Q_OBJECT

private slots:
    // Seam 1 - parseShipHhmm
    void parsesPaddedHhMmAcrossTheDay();
    void parsesTheDayBoundaries();
    void refusesEverythingElse();
    void parsesAViewIntoALongerBuffer();

    // Seam 2 - formatShip12
    void formatsTheTwelveHourTable();
    void formatsNothingOutsideTheDay();
    void formatNeverLeaksMeridiemOrLeadingZero();

    // Seam 3 - round trip
    void roundTripsEveryTableRow();
    void anInvalidStringFeedsAnEmptyClock();

    // Seam 5 - shipTime (Brief 13 PR 2; tdd-01 6.4.3)
    void shipTimeShiftsAnInstantByTheOffset();
    void shipTimeWithNoOffsetIsTheSameInstant();
    void shipTimeRollsTheDateBackAcrossMidnight();
    void shipTimeReadsALocalStampThroughUtc();
    void shipTimeOfAnInvalidStampIsInvalid();
    void shipTimeAnswersInUtcSoNoZoneIsConsulted();
};

void TstTimeDomain::parsesPaddedHhMmAcrossTheDay()
{
    QCOMPARE(TimeDomain::parseShipHhmm(QStringLiteral("08:00")), 480);
    QCOMPARE(TimeDomain::parseShipHhmm(QStringLiteral("16:30")), 990);
    QCOMPARE(TimeDomain::parseShipHhmm(QStringLiteral("09:05")), 545);
    QCOMPARE(TimeDomain::parseShipHhmm(QStringLiteral("15:57")), 957);
}

void TstTimeDomain::parsesTheDayBoundaries()
{
    QCOMPARE(TimeDomain::parseShipHhmm(QStringLiteral("00:00")), 0);
    QCOMPARE(TimeDomain::parseShipHhmm(QStringLiteral("12:00")), 720);
    QCOMPARE(TimeDomain::parseShipHhmm(QStringLiteral("23:59")), 1439);
}

void TstTimeDomain::refusesEverythingElse()
{
    const QVector<const char *> bad{
        "", "8:00", "24:00", "08:60", "0800", "08:0a", "a8:00",
        "08-00", "008:00", " 08:00", "08:00 ", "noon", "08:00:00", ":::::",
    };
    for (const char *text : bad) {
        const QString value = QString::fromLatin1(text);
        QVERIFY2(TimeDomain::parseShipHhmm(value) == -1, text);
    }
    // A default-constructed view is not a clock either.
    QCOMPARE(TimeDomain::parseShipHhmm(QStringView()), -1);
}

void TstTimeDomain::parsesAViewIntoALongerBuffer()
{
    // The seam takes a view, so a caller may hand it a window onto a longer
    // buffer without allocating. That window must parse exactly as the string.
    const QString buffer = QStringLiteral("start=16:30;end=18:00");
    QCOMPARE(TimeDomain::parseShipHhmm(QStringView(buffer).mid(6, 5)), 990);
    QCOMPARE(TimeDomain::parseShipHhmm(QStringView(buffer).mid(16, 5)), 1080);
    // One character wider and it is no longer a clock.
    QCOMPARE(TimeDomain::parseShipHhmm(QStringView(buffer).mid(6, 6)), -1);
}

void TstTimeDomain::formatsTheTwelveHourTable()
{
    for (const FormatRow &row : formatTable()) {
        QCOMPARE(TimeDomain::formatShip12(row.minutes),
                 QString::fromLatin1(row.clock));
    }
}

void TstTimeDomain::formatsNothingOutsideTheDay()
{
    QVERIFY(TimeDomain::formatShip12(-1).isEmpty());
    QVERIFY(TimeDomain::formatShip12(1440).isEmpty());
    QVERIFY(TimeDomain::formatShip12(INT_MIN).isEmpty());
    QVERIFY(TimeDomain::formatShip12(INT_MAX).isEmpty());
}

void TstTimeDomain::formatNeverLeaksMeridiemOrLeadingZero()
{
    // Pinned as a loop, not as eight literals: the invariant is about the whole
    // range, and a literal list would let a later edit break the gap between
    // the pinned rows.
    for (int minutes = 0; minutes <= 1439; ++minutes) {
        const QString out = TimeDomain::formatShip12(minutes);
        const QByteArray why = QByteArray::number(minutes) + " -> " + out.toUtf8();
        QVERIFY2(!out.isEmpty(), why.constData());
        QVERIFY2(!out.contains(QStringLiteral("AM")), why.constData());
        QVERIFY2(!out.contains(QStringLiteral("PM")), why.constData());
        QVERIFY2(!out.contains(QStringLiteral("am")), why.constData());
        QVERIFY2(!out.contains(QStringLiteral("pm")), why.constData());
        const QStringList parts = out.split(QLatin1Char(':'));
        QVERIFY2(parts.size() == 2, why.constData());
        QVERIFY2(!parts.at(0).startsWith(QLatin1Char('0')), why.constData());
        const int shown = parts.at(0).toInt();
        QVERIFY2(shown >= 1 && shown <= 12, why.constData());
        QVERIFY2(parts.at(1).size() == 2, why.constData());
        QVERIFY2(parts.at(1).toInt() == minutes % 60, why.constData());
    }
}

void TstTimeDomain::roundTripsEveryTableRow()
{
    for (const FormatRow &row : formatTable()) {
        const QString clock = TimeDomain::formatShip12(row.minutes);
        QCOMPARE(clock, QString::fromLatin1(row.clock));
        // The 24-hour spelling of the same minute parses back to it.
        const QString padded = QStringLiteral("%1:%2")
                                   .arg(row.minutes / 60, 2, 10, QLatin1Char('0'))
                                   .arg(row.minutes % 60, 2, 10, QLatin1Char('0'));
        QCOMPARE(TimeDomain::parseShipHhmm(padded), row.minutes);
        QCOMPARE(TimeDomain::formatShip12(TimeDomain::parseShipHhmm(padded)),
                 QString::fromLatin1(row.clock));
    }
}

void TstTimeDomain::anInvalidStringFeedsAnEmptyClock()
{
    // The exact chain the ashore path relies on: an unusable curator value
    // parses to -1, and -1 formats to nothing rather than to a wrong clock.
    const int minutes = TimeDomain::parseShipHhmm(QStringLiteral("7:00"));
    QCOMPARE(minutes, -1);
    QVERIFY(TimeDomain::formatShip12(minutes).isEmpty());
}

void TstTimeDomain::shipTimeShiftsAnInstantByTheOffset()
{
    // The Halifax case Brief 13 rule R1 runs on: 17:47Z at -180 is 14:47 ship
    // time, which is minute 887 of the ship day.
    const QDateTime utc(QDate(2026, 9, 28), QTime(17, 47), QTimeZone::UTC);
    const QDateTime ship = TimeDomain::shipTime(utc, -180);
    QCOMPARE(ship.date(), QDate(2026, 9, 28));
    QCOMPARE(ship.time(), QTime(14, 47));
    QCOMPARE(ship.time().hour() * 60 + ship.time().minute(), 887);

    // The other direction: Barcelona in summer is UTC+120.
    const QDateTime east = TimeDomain::shipTime(utc, 120);
    QCOMPARE(east.date(), QDate(2026, 9, 28));
    QCOMPARE(east.time(), QTime(19, 47));
}

void TstTimeDomain::shipTimeWithNoOffsetIsTheSameInstant()
{
    // Boundary. Zero is a legal offset, not "no offset given" - that distinction
    // lives in the std::optional the caller holds, never in this function.
    const QDateTime utc(QDate(2026, 9, 28), QTime(17, 47), QTimeZone::UTC);
    QCOMPARE(TimeDomain::shipTime(utc, 0), utc);
}

void TstTimeDomain::shipTimeRollsTheDateBackAcrossMidnight()
{
    // The slackLive boundary. A negative offset near UTC midnight puts the ship
    // on the previous calendar day, which is exactly the comparison Brief 13
    // K30 makes against the day's own date.
    const QDateTime utc(QDate(2026, 9, 28), QTime(1, 0), QTimeZone::UTC);
    const QDateTime ship = TimeDomain::shipTime(utc, -180);
    QCOMPARE(ship.date(), QDate(2026, 9, 27));
    QCOMPARE(ship.time(), QTime(22, 0));

    // And forward, at the other end of the day.
    const QDateTime late(QDate(2026, 9, 28), QTime(23, 30), QTimeZone::UTC);
    const QDateTime ahead = TimeDomain::shipTime(late, 120);
    QCOMPARE(ahead.date(), QDate(2026, 9, 29));
    QCOMPARE(ahead.time(), QTime(1, 30));
}

void TstTimeDomain::shipTimeReadsALocalStampThroughUtc()
{
    // A caller that hands over a local-spec stamp gets the same answer as one
    // that converted first, so a device zone can never leak into the ship clock
    // by way of the argument's spec.
    const QDateTime local(QDate(2026, 9, 28), QTime(17, 47), QTimeZone::LocalTime);
    QCOMPARE(TimeDomain::shipTime(local, -180), TimeDomain::shipTime(local.toUTC(), -180));
}

void TstTimeDomain::shipTimeOfAnInvalidStampIsInvalid()
{
    // Error. An unset clock stays unset rather than becoming the epoch, so a
    // caller cannot paint 1970 as a ship time.
    QVERIFY(!TimeDomain::shipTime(QDateTime(), -180).isValid());
    QVERIFY(!TimeDomain::shipTime(QDateTime(), 0).isValid());
}

void TstTimeDomain::shipTimeAnswersInUtcSoNoZoneIsConsulted()
{
    // The answer is a wall clock the caller reads .date() and .time() off. If it
    // came back in local spec, those two would be the device zone's answer and
    // K7 would be defeated silently.
    const QDateTime utc(QDate(2026, 9, 28), QTime(17, 47), QTimeZone::UTC);
    QCOMPARE(TimeDomain::shipTime(utc, -180).timeSpec(), Qt::UTC);
    QCOMPARE(TimeDomain::shipTime(QDateTime(QDate(2026, 9, 28), QTime(6, 0),
                                            QTimeZone::LocalTime),
                                  -180)
                 .timeSpec(),
             Qt::UTC);
}

QTEST_MAIN(TstTimeDomain)
#include "tst_time_domain.moc"
