// TimeDomain: ship-time parse, format, and offset table. No window, no clock.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QDateTime>
#include <QTime>
#include <QTimeZone>

#include "TimeDomain.h"

class TstTimeDomain : public QObject
{
    Q_OBJECT

private slots:
    void parseShipHhmm_data();
    void parseShipHhmm();

    void formatShip12_data();
    void formatShip12();

    void offsetForMissingIsBlocked();
    void offsetForZeroIsConfirmedUtc();
    void offsetForKeepsANonZeroOffset();

    void shipTimeAddsTheOffset();
    void shipTimeSubtractsANegativeOffset();
    void shipTimeRejectsInvalidUtc();

    void shipTodayStaysOnTheUtcDate();
    void shipTodayCrossesMidnightEast();
    void shipTodayCrossesMidnightWest();
    void shipTodayRejectsInvalidUtc();

    void solveAnchorsOnAKnownOffset();
    void solveWithoutAnAnchorStaysUnsolved();
    void solveEmptyStampsStayUnsolved();
    void solveUsesTheEarliestAnchor();

    void splitOnJumpKeepsOneClock();
    void splitOnJumpSplitsWhenTheOffsetSteps();
    void splitOnJumpEmptyStampsKeepTheClock();
    void splitOnJumpIgnoresAStampWithoutOffset();
    void splitOnJumpSolvesFromAnUnsolvedClock();

    void propagateUsesTheClockOffset();
    void propagatePrefersTheStampOffset();
    void propagateUnsolvedBareStampReturnsZero();
};

void TstTimeDomain::parseShipHhmm_data()
{
    QTest::addColumn<QString>("text");
    QTest::addColumn<int>("minutes");

    QTest::newRow("afternoon") << QStringLiteral("16:30") << 990;
    QTest::newRow("morning") << QStringLiteral("08:00") << 480;
    QTest::newRow("midnight") << QStringLiteral("00:00") << 0;
    QTest::newRow("last minute") << QStringLiteral("23:59") << 1439;
    QTest::newRow("24-hour value") << QStringLiteral("24:00") << -1;
    QTest::newRow("unpadded") << QStringLiteral("4:30") << -1;
    QTest::newRow("unparsable") << QStringLiteral("4:30 PM") << -1;
    QTest::newRow("empty") << QString() << -1;
    QTest::newRow("bad minute") << QStringLiteral("08:60") << -1;
    QTest::newRow("non-digit") << QStringLiteral("0A:00") << -1;
    QTest::newRow("whitespace") << QStringLiteral(" 16:30") << 990;
}

void TstTimeDomain::parseShipHhmm()
{
    QFETCH(QString, text);
    QFETCH(int, minutes);
    QCOMPARE(TimeDomain::parseShipHhmm(text), minutes);
}

void TstTimeDomain::formatShip12_data()
{
    QTest::addColumn<int>("minutes");
    QTest::addColumn<QString>("text");

    QTest::newRow("halifax leave-by") << 957 << QStringLiteral("3:57");
    QTest::newRow("midnight") << 0 << QStringLiteral("12:00");
    QTest::newRow("noon") << 720 << QStringLiteral("12:00");
    QTest::newRow("afternoon") << 990 << QStringLiteral("4:30");
    QTest::newRow("one am") << 60 << QStringLiteral("1:00");
    QTest::newRow("last minute") << 1439 << QStringLiteral("11:59");
    QTest::newRow("negative") << -1 << QString();
    QTest::newRow("24-hour minutes") << 1440 << QString();
}

void TstTimeDomain::formatShip12()
{
    QFETCH(int, minutes);
    QFETCH(QString, text);
    QCOMPARE(TimeDomain::formatShip12(minutes), text);
}

void TstTimeDomain::offsetForMissingIsBlocked()
{
    const TimeDomain::DayRow day;
    QVERIFY(!TimeDomain::offsetFor(day).has_value());
}

void TstTimeDomain::offsetForZeroIsConfirmedUtc()
{
    TimeDomain::DayRow day;
    day.shipTimeOffsetMin = 0;
    const std::optional<int> offset = TimeDomain::offsetFor(day);
    QVERIFY(offset.has_value());
    QCOMPARE(*offset, 0);
}

void TstTimeDomain::offsetForKeepsANonZeroOffset()
{
    TimeDomain::DayRow day;
    day.shipTimeOffsetMin = 360;
    QCOMPARE(TimeDomain::offsetFor(day), std::optional<int>{360});
}

void TstTimeDomain::shipTimeAddsTheOffset()
{
    const QDateTime utc(QDate(2026, 10, 1), QTime(2, 0), QTimeZone::utc());
    const QDateTime ship = TimeDomain::shipTime(utc, 180);
    QCOMPARE(ship.date(), QDate(2026, 10, 1));
    QCOMPARE(ship.time(), QTime(5, 0));
}

void TstTimeDomain::shipTimeSubtractsANegativeOffset()
{
    const QDateTime utc(QDate(2026, 10, 1), QTime(5, 0), QTimeZone::utc());
    const QDateTime ship = TimeDomain::shipTime(utc, -180);
    QCOMPARE(ship.date(), QDate(2026, 10, 1));
    QCOMPARE(ship.time(), QTime(2, 0));
}

void TstTimeDomain::shipTimeRejectsInvalidUtc()
{
    QVERIFY(!TimeDomain::shipTime(QDateTime(), 180).isValid());
}

void TstTimeDomain::shipTodayStaysOnTheUtcDate()
{
    const QDateTime utc(QDate(2026, 10, 1), QTime(12, 0), QTimeZone::utc());
    QCOMPARE(TimeDomain::shipToday(utc, -180), QDate(2026, 10, 1));
}

void TstTimeDomain::shipTodayCrossesMidnightEast()
{
    const QDateTime utc(QDate(2026, 10, 1), QTime(23, 0), QTimeZone::utc());
    QCOMPARE(TimeDomain::shipToday(utc, 120), QDate(2026, 10, 2));
}

void TstTimeDomain::shipTodayCrossesMidnightWest()
{
    const QDateTime utc(QDate(2026, 10, 1), QTime(1, 0), QTimeZone::utc());
    QCOMPARE(TimeDomain::shipToday(utc, -180), QDate(2026, 9, 30));
}

void TstTimeDomain::shipTodayRejectsInvalidUtc()
{
    QVERIFY(!TimeDomain::shipToday(QDateTime(), 180).isValid());
}

void TstTimeDomain::solveAnchorsOnAKnownOffset()
{
    TimeDomain::PhotoStamp stamp;
    stamp.deviceId = QStringLiteral("cam-1");
    stamp.wallAt = QDateTime(QDate(2026, 10, 1), QTime(12, 0), QTimeZone::utc());
    stamp.offsetMin = 180;

    TimeDomain::Itinerary itinerary;
    itinerary.segmentId = QStringLiteral("escape");

    const TimeDomain::DeviceClock clock = TimeDomain::solve({stamp}, itinerary);
    QCOMPARE(clock.deviceId, QStringLiteral("cam-1"));
    QCOMPARE(clock.segmentId, QStringLiteral("escape"));
    QCOMPARE(clock.offsetMin, 180);
    QVERIFY(clock.solved);
    QCOMPARE(clock.confidence, 1.0);
}

void TstTimeDomain::solveWithoutAnAnchorStaysUnsolved()
{
    TimeDomain::PhotoStamp stamp;
    stamp.deviceId = QStringLiteral("cam-1");
    stamp.wallAt = QDateTime(QDate(2026, 10, 1), QTime(12, 0), QTimeZone::utc());

    TimeDomain::Itinerary itinerary;
    itinerary.segmentId = QStringLiteral("escape");

    const TimeDomain::DeviceClock clock = TimeDomain::solve({stamp}, itinerary);
    QCOMPARE(clock.deviceId, QStringLiteral("cam-1"));
    QCOMPARE(clock.segmentId, QStringLiteral("escape"));
    QVERIFY(!clock.solved);
    QCOMPARE(clock.confidence, 0.0);
}

void TstTimeDomain::solveEmptyStampsStayUnsolved()
{
    TimeDomain::Itinerary itinerary;
    itinerary.segmentId = QStringLiteral("escape");
    const TimeDomain::DeviceClock clock = TimeDomain::solve({}, itinerary);
    QVERIFY(clock.deviceId.isEmpty());
    QCOMPARE(clock.segmentId, QStringLiteral("escape"));
    QVERIFY(!clock.solved);
}

void TstTimeDomain::solveUsesTheEarliestAnchor()
{
    TimeDomain::PhotoStamp later;
    later.deviceId = QStringLiteral("cam-1");
    later.wallAt = QDateTime(QDate(2026, 10, 5), QTime(10, 0), QTimeZone::utc());
    later.offsetMin = 240;
    TimeDomain::PhotoStamp early;
    early.deviceId = QStringLiteral("cam-1");
    early.wallAt = QDateTime(QDate(2026, 10, 4), QTime(10, 0), QTimeZone::utc());
    early.offsetMin = 180;

    TimeDomain::Itinerary itinerary;
    itinerary.segmentId = QStringLiteral("escape");

    const TimeDomain::DeviceClock clock = TimeDomain::solve({later, early}, itinerary);
    QCOMPARE(clock.offsetMin, 180);
    QVERIFY(clock.solved);
}

void TstTimeDomain::splitOnJumpKeepsOneClock()
{
    TimeDomain::DeviceClock clock;
    clock.deviceId = QStringLiteral("cam-1");
    clock.segmentId = QStringLiteral("escape");
    clock.offsetMin = 180;
    clock.solved = true;
    clock.confidence = 1.0;

    TimeDomain::PhotoStamp a;
    a.offsetMin = 180;
    a.wallAt = QDateTime(QDate(2026, 10, 1), QTime(10, 0), QTimeZone::utc());
    TimeDomain::PhotoStamp b;
    b.offsetMin = 180;
    b.wallAt = QDateTime(QDate(2026, 10, 1), QTime(12, 0), QTimeZone::utc());

    const QVector<TimeDomain::DeviceClock> clocks = TimeDomain::splitOnJump(clock, {a, b});
    QCOMPARE(clocks.size(), 1);
    QCOMPARE(clocks.front().offsetMin, 180);
    QVERIFY(clocks.front().solved);
}

void TstTimeDomain::splitOnJumpSplitsWhenTheOffsetSteps()
{
    TimeDomain::DeviceClock clock;
    clock.deviceId = QStringLiteral("cam-1");
    clock.segmentId = QStringLiteral("escape");
    clock.offsetMin = 180;
    clock.solved = true;

    TimeDomain::PhotoStamp early;
    early.deviceId = QStringLiteral("cam-1");
    early.offsetMin = 180;
    early.wallAt = QDateTime(QDate(2026, 10, 4), QTime(10, 0), QTimeZone::utc());
    TimeDomain::PhotoStamp later;
    later.deviceId = QStringLiteral("cam-1");
    later.offsetMin = 240;
    later.wallAt = QDateTime(QDate(2026, 10, 5), QTime(10, 0), QTimeZone::utc());

    const QVector<TimeDomain::DeviceClock> clocks = TimeDomain::splitOnJump(clock, {later, early});
    QCOMPARE(clocks.size(), 2);
    QCOMPARE(clocks.at(0).offsetMin, 180);
    QCOMPARE(clocks.at(1).offsetMin, 240);
    QVERIFY(clocks.at(1).solved);
}

void TstTimeDomain::splitOnJumpEmptyStampsKeepTheClock()
{
    TimeDomain::DeviceClock clock;
    clock.offsetMin = 180;
    clock.solved = true;
    const QVector<TimeDomain::DeviceClock> clocks = TimeDomain::splitOnJump(clock, {});
    QCOMPARE(clocks.size(), 1);
    QCOMPARE(clocks.front().offsetMin, 180);
}

void TstTimeDomain::splitOnJumpIgnoresAStampWithoutOffset()
{
    TimeDomain::DeviceClock clock;
    clock.offsetMin = 180;
    clock.solved = true;
    TimeDomain::PhotoStamp bare;
    bare.wallAt = QDateTime(QDate(2026, 10, 1), QTime(11, 0), QTimeZone::utc());
    const QVector<TimeDomain::DeviceClock> clocks = TimeDomain::splitOnJump(clock, {bare});
    QCOMPARE(clocks.size(), 1);
    QCOMPARE(clocks.front().offsetMin, 180);
}

void TstTimeDomain::splitOnJumpSolvesFromAnUnsolvedClock()
{
    TimeDomain::DeviceClock clock;
    TimeDomain::PhotoStamp stamp;
    stamp.offsetMin = 180;
    stamp.wallAt = QDateTime(QDate(2026, 10, 1), QTime(10, 0), QTimeZone::utc());
    const QVector<TimeDomain::DeviceClock> clocks = TimeDomain::splitOnJump(clock, {stamp});
    QCOMPARE(clocks.size(), 1);
    QCOMPARE(clocks.front().offsetMin, 180);
    QVERIFY(clocks.front().solved);
}

void TstTimeDomain::propagateUsesTheClockOffset()
{
    TimeDomain::DeviceClock clock;
    clock.offsetMin = 180;
    clock.solved = true;
    TimeDomain::PhotoStamp stamp;
    QCOMPARE(TimeDomain::propagate(clock, stamp), 180);
}

void TstTimeDomain::propagatePrefersTheStampOffset()
{
    TimeDomain::DeviceClock clock;
    clock.offsetMin = 180;
    clock.solved = true;
    TimeDomain::PhotoStamp stamp;
    stamp.offsetMin = 240;
    QCOMPARE(TimeDomain::propagate(clock, stamp), 240);
}

void TstTimeDomain::propagateUnsolvedBareStampReturnsZero()
{
    TimeDomain::DeviceClock clock;
    TimeDomain::PhotoStamp stamp;
    QCOMPARE(TimeDomain::propagate(clock, stamp), 0);
}

QTEST_MAIN(TstTimeDomain)
#include "tst_time_domain.moc"
