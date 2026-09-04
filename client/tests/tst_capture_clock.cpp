// Brief 15 PR 1. K9 offset from DayIdentityRow::segmentTimeOffsetMin (typed
// optional, no extra bag) and K22 stamp math. No EXIF field on ClockInput.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QDateTime>
#include <QFile>
#include <QTime>
#include <QTimeZone>

#include "DayIdentity.h"
#include "capture/CaptureClock.h"

class TstCaptureClock : public QObject
{
    Q_OBJECT

private slots:
    void presentZeroIsDayField();
    void presentNonzeroIsDayField();
    void absentIsUnknown();
    void nullDayIsUnknownWithEmptyDate();
    void stampAddsUtcOffsetWhenDayField();
    void stampShiftsShipAtByDayOffset();
    void unknownSourceZeroesDetectedOffsetAndConfidence();
    void exifIsRefusedAsSource();
    void headerHasNoExifField();
};

void TstCaptureClock::presentZeroIsDayField()
{
    DayIdentityRow row;
    row.date = QDate(2026, 9, 28);
    row.id = QStringLiteral("day_02");
    row.portName = QStringLiteral("Halifax");
    row.segmentTimeOffsetMin = 0;

    const DayStamp day = dayStampFrom(&row);
    QCOMPARE(day.date, QStringLiteral("2026-09-28"));
    QCOMPARE(day.dayId, QStringLiteral("day_02"));
    QCOMPARE(day.portName, QStringLiteral("Halifax"));
    QCOMPARE(day.shipOffsetMin, std::optional<int>{0});
    QCOMPARE(day.offsetSource, QStringLiteral("day_field"));
    QVERIFY(day.occasionId.isEmpty());

    ClockInput in;
    in.utc = QDateTime(QDate(2026, 9, 28), QTime(17, 3, 11), QTimeZone::UTC);
    in.wall = QDateTime(QDate(2026, 9, 28), QTime(14, 3, 11),
                        QTimeZone::fromSecondsAheadOfUtc(-3 * 3600));
    in.dayOffsetMin = day.shipOffsetMin.value_or(0);
    in.offsetSource = day.offsetSource;
    const ClockStamp out = stamp(in);
    QCOMPARE(out.confidence, 0.4);
    QCOMPARE(out.source, QStringLiteral("day_field"));
    QCOMPARE(out.detectedOffsetMin, -180);
}

void TstCaptureClock::presentNonzeroIsDayField()
{
    DayIdentityRow row;
    row.date = QDate(2026, 10, 12);
    row.id = QStringLiteral("day_16");
    row.portName = QStringLiteral("Barcelona");
    row.segmentTimeOffsetMin = 360;

    const DayStamp day = dayStampFrom(&row);
    QCOMPARE(day.shipOffsetMin, std::optional<int>{360});
    QCOMPARE(day.offsetSource, QStringLiteral("day_field"));

    ClockInput in;
    in.utc = QDateTime(QDate(2026, 10, 12), QTime(10, 0, 0), QTimeZone::UTC);
    in.wall = in.utc;
    in.dayOffsetMin = day.shipOffsetMin.value_or(0);
    in.offsetSource = day.offsetSource;
    const ClockStamp out = stamp(in);
    QCOMPARE(out.confidence, 0.4);
    QCOMPARE(out.source, QStringLiteral("day_field"));
    QCOMPARE(out.shipAt.toUTC(), in.utc.toUTC().addSecs(360 * 60));
}

void TstCaptureClock::absentIsUnknown()
{
    DayIdentityRow row;
    row.date = QDate(2026, 9, 30);
    row.id = QStringLiteral("day_04");
    row.segmentTimeOffsetMin = std::nullopt;

    const DayStamp day = dayStampFrom(&row);
    QVERIFY(!day.shipOffsetMin.has_value());
    QCOMPARE(day.offsetSource, QStringLiteral("unknown"));

    ClockInput in;
    in.utc = QDateTime(QDate(2026, 9, 30), QTime(12, 0, 0), QTimeZone::UTC);
    in.wall = QDateTime(QDate(2026, 9, 30), QTime(9, 0, 0),
                        QTimeZone::fromSecondsAheadOfUtc(-3 * 3600));
    in.dayOffsetMin = day.shipOffsetMin.value_or(0);
    in.offsetSource = day.offsetSource;
    const ClockStamp out = stamp(in);
    QCOMPARE(out.confidence, 0.0);
    QCOMPARE(out.source, QStringLiteral("unknown"));
    QCOMPARE(out.detectedOffsetMin, 0);
    QCOMPARE(out.shipAt.toUTC(), in.utc.toUTC());
}

void TstCaptureClock::nullDayIsUnknownWithEmptyDate()
{
    const DayStamp day = dayStampFrom(nullptr);
    QVERIFY(day.date.isEmpty());
    QVERIFY(day.dayId.isEmpty());
    QVERIFY(day.portName.isEmpty());
    QVERIFY(!day.shipOffsetMin.has_value());
    QCOMPARE(day.offsetSource, QStringLiteral("unknown"));
    QVERIFY(day.occasionId.isEmpty());
}

void TstCaptureClock::stampAddsUtcOffsetWhenDayField()
{
    ClockInput in;
    in.utc = QDateTime(QDate(2026, 9, 27), QTime(17, 3, 11), QTimeZone::UTC);
    in.wall = QDateTime(QDate(2026, 9, 27), QTime(14, 3, 11),
                        QTimeZone::fromSecondsAheadOfUtc(-3 * 3600));
    in.dayOffsetMin = 0;
    in.offsetSource = QStringLiteral("day_field");

    const ClockStamp out = stamp(in);
    QCOMPARE(out.shipAt.toUTC(), in.utc.toUTC());
    QCOMPARE(out.wallAt, in.wall);
    QCOMPARE(out.detectedOffsetMin, -180);
    QCOMPARE(out.confidence, 0.4);
    QCOMPARE(out.source, QStringLiteral("day_field"));
}

void TstCaptureClock::stampShiftsShipAtByDayOffset()
{
    ClockInput in;
    in.utc = QDateTime(QDate(2026, 9, 27), QTime(14, 3, 11), QTimeZone::UTC);
    in.wall = QDateTime(QDate(2026, 9, 27), QTime(14, 3, 11),
                        QTimeZone::fromSecondsAheadOfUtc(-3 * 3600));
    in.dayOffsetMin = 360;
    in.offsetSource = QStringLiteral("day_field");

    const ClockStamp out = stamp(in);
    QCOMPARE(out.shipAt.toUTC(), in.utc.toUTC().addSecs(360 * 60));
    QCOMPARE(out.detectedOffsetMin, -180 - 360);
}

void TstCaptureClock::unknownSourceZeroesDetectedOffsetAndConfidence()
{
    ClockInput in;
    in.utc = QDateTime(QDate(2026, 9, 27), QTime(14, 3, 11), QTimeZone::UTC);
    in.wall = QDateTime(QDate(2026, 9, 27), QTime(11, 3, 11),
                        QTimeZone::fromSecondsAheadOfUtc(-3 * 3600));
    in.dayOffsetMin = 0;
    in.offsetSource = QStringLiteral("unknown");

    const ClockStamp out = stamp(in);
    QCOMPARE(out.detectedOffsetMin, 0);
    QCOMPARE(out.confidence, 0.0);
    QCOMPARE(out.source, QStringLiteral("unknown"));
    QCOMPARE(out.wallAt, in.wall);
}

void TstCaptureClock::exifIsRefusedAsSource()
{
    ClockInput in;
    in.utc = QDateTime(QDate(2026, 9, 27), QTime(14, 3, 11), QTimeZone::UTC);
    in.wall = QDateTime(QDate(2026, 9, 27), QTime(11, 3, 11),
                        QTimeZone::fromSecondsAheadOfUtc(-3 * 3600));
    in.dayOffsetMin = 0;
    in.offsetSource = QStringLiteral("exif");

    const ClockStamp out = stamp(in);
    QVERIFY(out.source != QStringLiteral("exif"));
    QCOMPARE(out.source, QStringLiteral("unknown"));
    QCOMPARE(out.confidence, 0.0);
    QCOMPARE(out.detectedOffsetMin, 0);
}

void TstCaptureClock::headerHasNoExifField()
{
    QFile header(QStringLiteral(TP_REPO_ROOT)
                 + QStringLiteral("/client/capture/CaptureClock.h"));
    QVERIFY(header.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString text = QString::fromUtf8(header.readAll());
    QVERIFY(!text.contains(QStringLiteral("exifOffsetMin")));
    QVERIFY(!text.contains(QStringLiteral("exif_offset")));
    QFile body(QStringLiteral(TP_REPO_ROOT)
               + QStringLiteral("/client/capture/CaptureClock.cpp"));
    QVERIFY(body.open(QIODevice::ReadOnly | QIODevice::Text));
    QVERIFY(!QString::fromUtf8(body.readAll()).contains(QStringLiteral("exifOffsetMin")));
}

QTEST_MAIN(TstCaptureClock)
#include "tst_capture_clock.moc"
