// CaptureClock: K9 offset mapper and K22 stamp. No EXIF. No disk.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QJsonObject>
#include <QTime>
#include <QTimeZone>

#include "CaptureClock.h"

class TstCaptureClock : public QObject
{
    Q_OBJECT

private slots:
    void extraPresentZeroIsDayField();
    void extraPresentNonzeroIsDayField();
    void extraAbsentIsUnknownZero();
    void shipAtIsUtcPlusOffset();
    void detectedOffsetUsesLocalMinusDay();
    void detectedOffsetUnknownIsZero();
    void fixtureOffsetUsedOnlyWhenExtraMissing();
    void extraNonNumberFallsThroughToFixture();
    void extraNonNumberWithoutFixtureIsUnknown();
    void neverEmitsExifSource();
    void emptyDayStillProducesStamp();
};

void TstCaptureClock::extraPresentZeroIsDayField()
{
    QJsonObject extra;
    extra.insert(QStringLiteral("ship_time_offset_min"), 0);
    const DayStamp day = resolveDayOffset(extra, 99);
    QCOMPARE(day.offsetSource, QStringLiteral("day_field"));
    QCOMPARE(day.shipOffsetMin, 0);
    ClockInput in;
    in.dayOffsetMin = day.shipOffsetMin;
    in.offsetSource = day.offsetSource;
    const ClockStamp stamp = stampClock(in);
    QCOMPARE(stamp.source, QStringLiteral("day_field"));
    QCOMPARE(stamp.confidence, 0.4);
    QCOMPARE(stamp.detectedOffsetMin, 0);
}

void TstCaptureClock::extraPresentNonzeroIsDayField()
{
    QJsonObject extra;
    extra.insert(QStringLiteral("ship_time_offset_min"), -180);
    const DayStamp day = resolveDayOffset(extra);
    QCOMPARE(day.offsetSource, QStringLiteral("day_field"));
    QCOMPARE(day.shipOffsetMin, -180);
    ClockInput in;
    in.dayOffsetMin = day.shipOffsetMin;
    in.offsetSource = day.offsetSource;
    const ClockStamp stamp = stampClock(in);
    QCOMPARE(stamp.source, QStringLiteral("day_field"));
    QCOMPARE(stamp.confidence, 0.4);
    QCOMPARE(stamp.detectedOffsetMin, 180);
}

void TstCaptureClock::extraAbsentIsUnknownZero()
{
    const DayStamp day = resolveDayOffset(QJsonObject());
    QCOMPARE(day.offsetSource, QStringLiteral("unknown"));
    QCOMPARE(day.shipOffsetMin, 0);
    ClockInput in;
    in.dayOffsetMin = day.shipOffsetMin;
    in.offsetSource = day.offsetSource;
    const ClockStamp stamp = stampClock(in);
    QCOMPARE(stamp.source, QStringLiteral("unknown"));
    QCOMPARE(stamp.confidence, 0.0);
    QCOMPARE(stamp.detectedOffsetMin, 0);
}

void TstCaptureClock::shipAtIsUtcPlusOffset()
{
    ClockInput in;
    in.utc = QDateTime(QDate(2026, 9, 27), QTime(14, 3, 11), QTimeZone::UTC);
    in.dayOffsetMin = 180;
    in.offsetSource = QStringLiteral("day_field");
    const ClockStamp stamp = stampClock(in);
    QCOMPARE(stamp.shipAt.toUTC(),
             QDateTime(QDate(2026, 9, 27), QTime(17, 3, 11), QTimeZone::UTC));
}

void TstCaptureClock::detectedOffsetUsesLocalMinusDay()
{
    const QTimeZone halifax = QTimeZone::fromSecondsAheadOfUtc(-3 * 3600);
    ClockInput in;
    in.utc = QDateTime(QDate(2026, 9, 27), QTime(17, 3, 11), QTimeZone::UTC);
    in.wall = QDateTime(QDate(2026, 9, 27), QTime(14, 3, 11), halifax);
    in.dayOffsetMin = 0;
    in.offsetSource = QStringLiteral("day_field");
    ClockStamp stamp = stampClock(in);
    QCOMPARE(stamp.detectedOffsetMin, -180);
    QCOMPARE(stamp.wallAt, in.wall);

    in.dayOffsetMin = -180;
    stamp = stampClock(in);
    QCOMPARE(stamp.detectedOffsetMin, 0);
}

void TstCaptureClock::detectedOffsetUnknownIsZero()
{
    const QTimeZone halifax = QTimeZone::fromSecondsAheadOfUtc(-3 * 3600);
    ClockInput in;
    in.wall = QDateTime(QDate(2026, 9, 27), QTime(14, 3, 11), halifax);
    in.dayOffsetMin = 0;
    in.offsetSource = QStringLiteral("unknown");
    const ClockStamp stamp = stampClock(in);
    QCOMPARE(stamp.detectedOffsetMin, 0);
}

void TstCaptureClock::fixtureOffsetUsedOnlyWhenExtraMissing()
{
    QJsonObject extra;
    extra.insert(QStringLiteral("ship_time_offset_min"), 0);
    const DayStamp hit = resolveDayOffset(extra, 60);
    QCOMPARE(hit.offsetSource, QStringLiteral("day_field"));
    QCOMPARE(hit.shipOffsetMin, 0);

    const DayStamp fromFixture = resolveDayOffset(QJsonObject(), 60);
    QCOMPARE(fromFixture.offsetSource, QStringLiteral("day_field"));
    QCOMPARE(fromFixture.shipOffsetMin, 60);
}

void TstCaptureClock::extraNonNumberFallsThroughToFixture()
{
    QJsonObject extra;
    extra.insert(QStringLiteral("ship_time_offset_min"), QStringLiteral("east"));
    const DayStamp day = resolveDayOffset(extra, 30);
    QCOMPARE(day.offsetSource, QStringLiteral("day_field"));
    QCOMPARE(day.shipOffsetMin, 30);
}

void TstCaptureClock::extraNonNumberWithoutFixtureIsUnknown()
{
    QJsonObject extra;
    extra.insert(QStringLiteral("ship_time_offset_min"), QStringLiteral("east"));
    const DayStamp day = resolveDayOffset(extra);
    QCOMPARE(day.offsetSource, QStringLiteral("unknown"));
    QCOMPARE(day.shipOffsetMin, 0);
}

void TstCaptureClock::neverEmitsExifSource()
{
    ClockInput in;
    in.offsetSource = QStringLiteral("exif");
    const ClockStamp stamp = stampClock(in);
    QVERIFY(stamp.source != QLatin1String("exif"));
    QCOMPARE(stamp.source, QStringLiteral("unknown"));

    QJsonObject extra;
    extra.insert(QStringLiteral("ship_time_offset_min"), -60);
    const DayStamp day = resolveDayOffset(extra);
    QVERIFY(day.offsetSource != QLatin1String("exif"));
}

void TstCaptureClock::emptyDayStillProducesStamp()
{
    const DayStamp day = resolveDayOffset(QJsonObject());
    QVERIFY(day.date.isEmpty());
    ClockInput in;
    in.utc = QDateTime(QDate(2026, 9, 27), QTime(12, 0, 0), QTimeZone::UTC);
    in.wall = in.utc;
    in.dayOffsetMin = day.shipOffsetMin;
    in.offsetSource = day.offsetSource;
    const ClockStamp stamp = stampClock(in);
    QVERIFY(stamp.shipAt.isValid());
    QCOMPARE(stamp.source, QStringLiteral("unknown"));
    QCOMPARE(stamp.confidence, 0.0);
}

QTEST_MAIN(TstCaptureClock)
#include "tst_capture_clock.moc"
