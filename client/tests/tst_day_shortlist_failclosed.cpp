// Brief 15 PR 10. Fail closed, C45, wide span.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QTimeZone>

#include "capture/DayShortlist.h"

namespace {

TripWindow escapeTrip(bool withOct13 = true)
{
    TripWindow trip;
    trip.start = QDate(2026, 9, 26);
    trip.end = QDate(2026, 10, 12);
    const struct {
        int y;
        int m;
        int d;
        int off;
    } rows[] = {
        {2026, 9, 25, -240},  {2026, 9, 26, -240}, {2026, 9, 27, -180},
        {2026, 9, 28, -180},  {2026, 9, 29, -180}, {2026, 9, 30, -180},
        {2026, 10, 1, -120},  {2026, 10, 2, -60},  {2026, 10, 3, 0},
        {2026, 10, 4, 0},     {2026, 10, 5, 60},   {2026, 10, 6, 60},
        {2026, 10, 7, 120},   {2026, 10, 8, 120},  {2026, 10, 9, 120},
        {2026, 10, 10, 120},  {2026, 10, 11, 120}, {2026, 10, 12, 120},
        {2026, 10, 13, 120},  {2026, 10, 14, 120},
    };
    for (const auto &r : rows) {
        const QDate d(r.y, r.m, r.d);
        if (!withOct13 && (d == QDate(2026, 10, 13) || d == QDate(2026, 10, 14)))
            continue;
        BinderDay day;
        day.date = d;
        day.id = QStringLiteral("day_") + d.toString(Qt::ISODate);
        day.shipOffsetMin = r.off;
        trip.days.append(day);
    }
    return trip;
}

ClockAnchor anc(qint64 mono, qint64 wall, int tz, int ship,
                const QString &boot = QStringLiteral("boot-a"),
                const QString &trust = QStringLiteral("none"),
                qint64 unc = 0, qint64 trusted = 0)
{
    ClockAnchor a;
    a.bootId = boot;
    a.monoMs = mono;
    a.wallMs = wall;
    a.tzOffsetMin = tz;
    a.shipOffsetMin = ship;
    a.trustedSource = trust;
    a.uncertaintyMs = unc;
    a.trustedMs = trusted;
    return a;
}

NeedsDayItem itemAt(qint64 wallMs, bool selfDating = false)
{
    NeedsDayItem item;
    item.id = QStringLiteral("need-1");
    item.wallMs = wallMs;
    item.utcMs = wallMs;
    item.selfDating = selfDating;
    item.deviceLocalId = QStringLiteral("dev-a");
    item.cameraWritten = true;
    item.generationAdded = 50;
    return item;
}

DayShortlist rank(const NeedsDayItem &item, const QVector<ClockAnchor> &anchors,
                  bool jumpOn = true, const TripWindow &trip = escapeTrip())
{
    ShortlistInput in;
    in.item = item;
    in.anchors = anchors;
    in.trip = trip;
    in.jumpRungsOverride = jumpOn;
    in.scheduledJumpNights = scheduledJumpNights(trip);
    return rankNeedsDay(in);
}

} // namespace

class TstDayShortlistFailClosed : public QObject
{
    Q_OBJECT

private slots:
    void fourTzDaysInsideTightSpanFailClosed();
    void failClosedEmpty();
    void failClosedSpanOverThree();
    void failClosedMissingOffset();
    void nineDayNeverThreeChips();
    void nineDayReasonIsNotNoZone();
    void c45Oct12ResolvesWithOct13Row();
    void c45MissingOct13CannotTellZeroChips();
    void missingOct13WithAnchorsZeroChips();
    void candidatesNeverFromItineraryAlone();
    void handSetClockWidensUntrimmed();
    void mtimeOnlyWidensUntrimmed();
    void rebootBracketWidensUntrimmed();
    void swappedBootOrderWidens();
    void jumpMsAcrossBootsIsZero();
    void selfDatingOutsideTripCannotTell();
    void yearBeforeTripCannotTell();
    void gpsSessionMissingOct13CannotTell();
    void gpsZeroUtcMissingOct13ZeroChips();
    void gpsOutsideTripFailsClosed();
};

void TstDayShortlistFailClosed::fourTzDaysInsideTightSpanFailClosed()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 4), QTime(12, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const QVector<ClockAnchor> a{
        anc(1'000, wall - 1'000, 0, 0),
        anc(1'000 + 2 * 86'400'000, wall + 1'000, 1440, 1440),
    };
    const auto sl = rank(itemAt(wall), a);
    QCOMPARE(sl.chips.size(), 0);
    QCOMPARE(sl.confidenceWord, QStringLiteral("Cannot tell"));
    QVERIFY(!sl.plainDays.isEmpty());
}

void TstDayShortlistFailClosed::failClosedEmpty()
{
    ShortlistInput in;
    in.item = itemAt(1);
    in.trip = escapeTrip();
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.confidenceWord, QStringLiteral("Cannot tell"));
    QCOMPARE(sl.chips.size(), 0);
}

void TstDayShortlistFailClosed::failClosedSpanOverThree()
{
    handSetClockWidensUntrimmed();
}

void TstDayShortlistFailClosed::failClosedMissingOffset()
{
    c45MissingOct13CannotTellZeroChips();
}

void TstDayShortlistFailClosed::nineDayNeverThreeChips()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 4), QTime(12, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 5LL * 86400'000, -240, -240),
                          anc(2'000, wall + 5LL * 86400'000, 120, 120)});
    QCOMPARE(sl.chips.size(), 0);
    QVERIFY(sl.plainDays.size() >= 9);
    QCOMPARE(sl.confidenceWord, QStringLiteral("Cannot tell"));
}

void TstDayShortlistFailClosed::nineDayReasonIsNotNoZone()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 4), QTime(12, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 5LL * 86400'000, -240, -240),
                          anc(2'000, wall + 5LL * 86400'000, 120, 120)});
    QCOMPARE(sl.chips.size(), 0);
    QVERIFY(sl.plainDays.size() >= 9);
    QVERIFY(sl.reasonLine != QStringLiteral("The photo has no time zone."));
}

void TstDayShortlistFailClosed::c45Oct12ResolvesWithOct13Row()
{
    // Failing day is 2026-10-12 (disembark). Closing row is 2026-10-13.
    const qint64 wall = QDateTime(QDate(2026, 10, 12), QTime(10, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall, true), {}, true, escapeTrip(true));
    QCOMPARE(sl.chips.size(), 1);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-10-12"));
    QVERIFY2(escapeTrip(true).days.size() >= 2, "2026-10-12 needs offset(2026-10-13)");
}

void TstDayShortlistFailClosed::c45MissingOct13CannotTellZeroChips()
{
    // 2026-10-12 photographs need offset(2026-10-13). Deleting that row
    // must fail closed, not silently pick another day.
    const qint64 wall = QDateTime(QDate(2026, 10, 12), QTime(10, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall, true), {}, true, escapeTrip(false));
    QCOMPARE(sl.confidenceWord, QStringLiteral("Cannot tell"));
    QCOMPARE(sl.chips.size(), 0);
}

void TstDayShortlistFailClosed::missingOct13WithAnchorsZeroChips()
{
    ShortlistInput miss;
    miss.item = itemAt(QDateTime(QDate(2026, 10, 12), QTime(10, 0), QTimeZone::UTC)
                           .toMSecsSinceEpoch());
    miss.anchors = {anc(1'000, miss.item.wallMs - 1'000, 120, 120),
                    anc(2'000, miss.item.wallMs + 1'000, 120, 120)};
    miss.trip = escapeTrip(false);
    miss.jumpRungsOverride = true;
    QCOMPARE(rankNeedsDay(miss).chips.size(), 0);
}

void TstDayShortlistFailClosed::candidatesNeverFromItineraryAlone()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 8), QTime(15, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    ShortlistInput in;
    in.item = itemAt(wall);
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    const DayShortlist sl = rankNeedsDay(in);
    QVERIFY(sl.candidateOffsetsMin.isEmpty());
    QCOMPARE(sl.confidenceWord, QStringLiteral("Cannot tell"));
    QCOMPARE(sl.chips.size(), 0);
}

void TstDayShortlistFailClosed::handSetClockWidensUntrimmed()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 2), QTime(12, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 10LL * 86400'000, -240, -240),
                          anc(2'000, wall + 10LL * 86400'000, 120, 120)});
    QCOMPARE(sl.confidenceWord, QStringLiteral("Cannot tell"));
    QCOMPARE(sl.chips.size(), 0);
    QVERIFY(sl.plainDays.size() > 3);
}

void TstDayShortlistFailClosed::mtimeOnlyWidensUntrimmed()
{
    NeedsDayItem item = itemAt(QDateTime(QDate(2026, 10, 2), QTime(12, 0),
                                         QTimeZone::UTC)
                                   .toMSecsSinceEpoch());
    item.mtimeOnly = true;
    item.utcMs.reset();
    const auto sl = rank(item,
                         {anc(1'000, item.wallMs - 12LL * 86400'000, -240, -240),
                          anc(2'000, item.wallMs + 12LL * 86400'000, 120, 120)});
    QCOMPARE(sl.confidenceWord, QStringLiteral("Cannot tell"));
    QCOMPARE(sl.chips.size(), 0);
    QVERIFY(sl.plainDays.size() > 3);
}

void TstDayShortlistFailClosed::rebootBracketWidensUntrimmed()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 2), QTime(12, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 8LL * 86400'000, -180, -180,
                              QStringLiteral("boot-a")),
                          anc(500, wall + 8LL * 86400'000, 120, 120,
                              QStringLiteral("boot-b"))});
    QCOMPARE(sl.confidenceWord, QStringLiteral("Cannot tell"));
    QCOMPARE(sl.chips.size(), 0);
    QCOMPARE(sl.reasonLine, QStringLiteral("The phone restarted in between."));
    QVERIFY(sl.plainDays.size() > 3);
}

void TstDayShortlistFailClosed::swappedBootOrderWidens()
{
    const qint64 midnight = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                                .toMSecsSinceEpoch();
    ShortlistInput swapped;
    swapped.item = itemAt(midnight);
    swapped.anchors = {anc(2'000, midnight + 8LL * 86400'000, 0, 0, QStringLiteral("boot-b")),
                       anc(1'000, midnight - 8LL * 86400'000, 0, 0, QStringLiteral("boot-a"))};
    swapped.trip = escapeTrip();
    QCOMPARE(rankNeedsDay(swapped).confidenceWord, QStringLiteral("Cannot tell"));
    QVERIFY(rankNeedsDay(swapped).plainDays.size() > 3);
}

void TstDayShortlistFailClosed::jumpMsAcrossBootsIsZero()
{
    ClockAnchor a;
    a.bootId = QStringLiteral("a");
    ClockAnchor b;
    b.bootId = QStringLiteral("b");
    QCOMPARE(jumpMs(a, b), qint64(0));
}

void TstDayShortlistFailClosed::selfDatingOutsideTripCannotTell()
{
    NeedsDayItem outside = itemAt(
        QDateTime(QDate(2020, 1, 1), QTime(12, 0), QTimeZone::UTC).toMSecsSinceEpoch(),
        true);
    QCOMPARE(rank(outside, {}).confidenceWord, QStringLiteral("Cannot tell"));
}

void TstDayShortlistFailClosed::yearBeforeTripCannotTell()
{
    ShortlistInput outsideYear;
    outsideYear.item = itemAt(
        QDateTime(QDate(2025, 1, 1), QTime(12, 0), QTimeZone::UTC).toMSecsSinceEpoch());
    const qint64 oy = *outsideYear.item.utcMs;
    outsideYear.anchors = {anc(1'000, oy - 1'000, 0, 0), anc(2'000, oy + 1'000, 0, 0)};
    outsideYear.trip = escapeTrip();
    outsideYear.jumpRungsOverride = true;
    QCOMPARE(rankNeedsDay(outsideYear).confidenceWord, QStringLiteral("Cannot tell"));
}

void TstDayShortlistFailClosed::gpsSessionMissingOct13CannotTell()
{
    ShortlistInput in;
    in.item = itemAt(1);
    in.trip = escapeTrip();
    NeedsDayItem gps = itemAt(1, true);
    gps.hasGps = true;
    gps.gpsUtcMs = QDateTime(QDate(2026, 10, 12), QTime(10, 0), QTimeZone::UTC)
                       .toMSecsSinceEpoch();
    in.sessionItems = {gps};
    in.item = itemAt(gps.gpsUtcMs);
    in.trip = escapeTrip(false);
    QCOMPARE(rankNeedsDay(in).confidenceWord, QStringLiteral("Cannot tell"));
}

void TstDayShortlistFailClosed::gpsZeroUtcMissingOct13ZeroChips()
{
    NeedsDayItem gps = itemAt(
        QDateTime(QDate(2026, 10, 12), QTime(10, 0), QTimeZone::UTC).toMSecsSinceEpoch());
    gps.hasGps = true;
    gps.gpsUtcMs = 0;
    gps.utcMs.reset();
    gps.wallMs = gps.wallMs;
    ShortlistInput g;
    g.item = gps;
    g.sessionItems = {gps};
    g.trip = escapeTrip(false);
    g.jumpRungsOverride = true;
    QCOMPARE(rankNeedsDay(g).chips.size(), 0);
}

void TstDayShortlistFailClosed::gpsOutsideTripFailsClosed()
{
    NeedsDayItem gps2 = itemAt(
        QDateTime(QDate(2020, 1, 1), QTime(12, 0), QTimeZone::UTC).toMSecsSinceEpoch());
    gps2.hasGps = true;
    gps2.gpsUtcMs = gps2.wallMs;
    ShortlistInput g2;
    g2.item = gps2;
    g2.sessionItems = {gps2};
    g2.trip = escapeTrip();
    QVERIFY(rankNeedsDay(g2).chips.isEmpty() || rankNeedsDay(g2).rung == QStringLiteral("5b")
            || rankNeedsDay(g2).confidenceWord == QStringLiteral("Cannot tell"));
}

QTEST_MAIN(TstDayShortlistFailClosed)
#include "tst_day_shortlist_failclosed.moc"
