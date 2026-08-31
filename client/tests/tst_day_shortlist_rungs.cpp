// Brief 15 PR 10. Ladder R0-R6.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QTimeZone>

#include "capture/DayShortlist.h"

namespace {

QByteArray readRepo(const QString &relative)
{
    QFile file(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(relative));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return file.readAll();
}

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

class TstDayShortlistRungs : public QObject
{
    Q_OBJECT

private slots:
    void equalSkewsOneCandidate();
    void untrustedEqualSkewIsR2();
    void jumpInsideTwoCandidates();
    void r0ReadsZeroAnchorsNoEstimate();
    void belowR0WritesEstimate();
    void r3MiddayPublishesDayBlanksHour();
    void r3MidnightFallsToR4();
    void noHourInterpolation();
    void windowsFallsPastR1R2R5();
    void midnightJumpWithRungsOffIsR4();
    void mixedTrustedSourcesIsR1OrR3();
    void anchorsOnlyBeforeItemStillRank();
    void anchorsOnlyAfterItemStillRank();
    void naiveWallWithoutUtcStillRanks();
    void r0BeatsGpsSession();
    void oneSidedTrustedBracketIsNotR1();
    void lowerUncertaintyBeatsEqualSpan();
};

void TstDayShortlistRungs::equalSkewsOneCandidate()
{
    const qint64 wall = 1'791'668'400'000 + 3'600'000;
    const auto sl = rank(itemAt(wall),
                         {anc(51'240'000, 1'791'668'400'000, -60, -60, QStringLiteral("boot-a"),
                              QStringLiteral("gnss"), 250, 1'791'668'399'750),
                          anc(60'000'000, 1'791'677'160'000, -60, -60, QStringLiteral("boot-a"),
                              QStringLiteral("gnss"), 250, 1'791'677'159'750)});
    QCOMPARE(sl.chips.size(), 1);
    QCOMPARE(sl.rung, QStringLiteral("R1"));
}

void TstDayShortlistRungs::untrustedEqualSkewIsR2()
{
    const qint64 wall = 1'791'668'400'000 + 3'600'000;
    ShortlistInput in;
    in.item = itemAt(wall);
    in.anchors = {anc(51'240'000, 1'791'668'400'000, -60, -60),
                  anc(60'000'000, 1'791'677'160'000, -60, -60)};
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    QCOMPARE(rankNeedsDay(in).rung, QStringLiteral("R2"));
}

void TstDayShortlistRungs::jumpInsideTwoCandidates()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 1'000, 0, 0),
                          anc(2'000, wall + 3'600'000, 0, 0)});
    QCOMPARE(sl.chips.size(), 2);
    QCOMPARE(sl.rung, QStringLiteral("R5"));
}

void TstDayShortlistRungs::r0ReadsZeroAnchorsNoEstimate()
{
    const qint64 wall = QDateTime(QDate(2026, 9, 28), QTime(15, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall, true),
                         {anc(1, wall - 1, -180, -180), anc(2, wall + 1, -180, -180)});
    QCOMPARE(sl.rung, QStringLiteral("R0"));
    QCOMPARE(sl.anchorsRead, false);
    QCOMPARE(sl.estimateMarker, false);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-09-28"));
}

void TstDayShortlistRungs::belowR0WritesEstimate()
{
    const qint64 wall = 1'791'668'400'000 + 3'600'000;
    const auto sl = rank(itemAt(wall),
                         {anc(51'240'000, 1'791'668'400'000, -60, -60),
                          anc(60'000'000, 1'791'677'160'000, -60, -60)});
    QVERIFY(sl.rung != QStringLiteral("R0"));
    QCOMPARE(sl.estimateMarker, true);
}

void TstDayShortlistRungs::r3MiddayPublishesDayBlanksHour()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 8), QTime(12, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    ShortlistInput in;
    in.item = itemAt(wall);
    in.anchors = {anc(1'000, wall - 1'000, -180, 120),
                  anc(2'000, wall + 1'000, 120, 120)};
    in.trip = escapeTrip();
    in.jumpRungsOverride = false;
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.rung, QStringLiteral("R3"));
    QCOMPARE(sl.chips.size(), 1);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-10-08"));
    QVERIFY(sl.shipClockHour.isEmpty());
}

void TstDayShortlistRungs::r3MidnightFallsToR4()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 8), QTime(0, 10), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    ShortlistInput in;
    in.item = itemAt(wall);
    in.anchors = {anc(1'000, wall - 1'000, -180, -180),
                  anc(2'000, wall + 1'000, 120, 120)};
    in.trip = escapeTrip();
    in.jumpRungsOverride = false;
    const DayShortlist sl = rankNeedsDay(in);
    QVERIFY(sl.rung == QStringLiteral("R4") || sl.rung == QStringLiteral("R6"));
    QVERIFY(sl.rung != QStringLiteral("R3"));
}

void TstDayShortlistRungs::noHourInterpolation()
{
    const QByteArray blob = readRepo(QStringLiteral("client/capture/DayShortlist.cpp"));
    QVERIFY2(!blob.contains("interpolate"), "R3 never interpolates the hour");
    const qint64 wall = QDateTime(QDate(2026, 10, 8), QTime(12, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    ShortlistInput in;
    in.item = itemAt(wall);
    in.anchors = {anc(1'000, wall - 1'000, -180, 120),
                  anc(2'000, wall + 1'000, 120, 120)};
    in.trip = escapeTrip();
    in.jumpRungsOverride = false;
    const DayShortlist sl = rankNeedsDay(in);
    QVERIFY(sl.shipClockHour.isEmpty());
}

void TstDayShortlistRungs::windowsFallsPastR1R2R5()
{
    const qint64 wall = 1'791'668'400'000 + 3'600'000;
    ShortlistInput in;
    in.item = itemAt(wall);
    in.anchors = {anc(51'240'000, 1'791'668'400'000, -60, -60, QStringLiteral("boot-a"),
                      QStringLiteral("gnss"), 250, 1'791'668'399'750),
                  anc(60'000'000, 1'791'677'160'000, -60, -60, QStringLiteral("boot-a"),
                      QStringLiteral("gnss"), 250, 1'791'677'159'750)};
    in.trip = escapeTrip();
    in.jumpRungsOverride = clockJumpRungsAvailable();
    const DayShortlist sl = rankNeedsDay(in);
#ifdef Q_OS_WIN
    QVERIFY(sl.rung != QStringLiteral("R1"));
    QVERIFY(sl.rung != QStringLiteral("R2"));
    QVERIFY(sl.rung != QStringLiteral("R5"));
    QVERIFY(sl.rung == QStringLiteral("R3") || sl.rung == QStringLiteral("R4")
            || sl.rung == QStringLiteral("R6"));
#endif
    in.jumpRungsOverride = true;
    const DayShortlist on = rankNeedsDay(in);
    QCOMPARE(on.rung, QStringLiteral("R1"));
}

void TstDayShortlistRungs::midnightJumpWithRungsOffIsR4()
{
    const qint64 midnight = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                                .toMSecsSinceEpoch();
    ShortlistInput jump;
    jump.item = itemAt(midnight);
    jump.anchors = {anc(1'000, midnight - 1'000, 0, 0),
                    anc(2'000, midnight + 3'600'000, 0, 0)};
    jump.trip = escapeTrip();
    jump.jumpRungsOverride = false;
    QCOMPARE(rankNeedsDay(jump).rung, QStringLiteral("R4"));
}

void TstDayShortlistRungs::mixedTrustedSourcesIsR1OrR3()
{
    const qint64 midnight = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                                .toMSecsSinceEpoch();
    ShortlistInput jump;
    jump.item = itemAt(midnight);
    jump.trip = escapeTrip();
    jump.jumpRungsOverride = true;
    jump.anchors = {anc(1'000, midnight - 1'000, 0, 0, QStringLiteral("boot-a"),
                        QStringLiteral("network_time"), 10),
                    anc(2'000, midnight + 1'000, 0, 0, QStringLiteral("boot-a"),
                        QStringLiteral("user_confirmed"), 20)};
    QVERIFY(rankNeedsDay(jump).rung == QStringLiteral("R1")
            || rankNeedsDay(jump).rung == QStringLiteral("R3"));
}

void TstDayShortlistRungs::anchorsOnlyBeforeItemStillRank()
{
    const qint64 midnight = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                                .toMSecsSinceEpoch();
    ShortlistInput past;
    past.item = itemAt(midnight + 10'000'000);
    past.anchors = {anc(1'000, midnight - 5'000, 0, 0),
                    anc(2'000, midnight - 1'000, 0, 0)};
    past.trip = escapeTrip();
    past.jumpRungsOverride = true;
    QVERIFY(!rankNeedsDay(past).rung.isEmpty());
}

void TstDayShortlistRungs::anchorsOnlyAfterItemStillRank()
{
    const qint64 midnight = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                                .toMSecsSinceEpoch();
    ShortlistInput future;
    future.item = itemAt(midnight - 10'000'000);
    future.anchors = {anc(1'000, midnight + 1'000, 0, 0),
                      anc(2'000, midnight + 5'000, 0, 0)};
    future.trip = escapeTrip();
    future.jumpRungsOverride = true;
    QVERIFY(!rankNeedsDay(future).rung.isEmpty());
}

void TstDayShortlistRungs::naiveWallWithoutUtcStillRanks()
{
    const qint64 midnight = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                                .toMSecsSinceEpoch();
    NeedsDayItem naive = itemAt(midnight);
    naive.utcMs.reset();
    QVERIFY(!rank(naive, {anc(1'000, midnight - 1'000, 0, 0),
                          anc(2'000, midnight + 1'000, 0, 0)})
                 .rung.isEmpty());
}

void TstDayShortlistRungs::r0BeatsGpsSession()
{
    const qint64 naive = QDateTime(QDate(2026, 10, 2), QTime(23, 30), QTimeZone::UTC)
                             .toMSecsSinceEpoch();
    const qint64 gpsUtc = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                              .toMSecsSinceEpoch();
    NeedsDayItem gps = itemAt(naive);
    gps.hasGps = true;
    gps.gpsUtcMs = gpsUtc;
    gps.wallMs = naive;
    NeedsDayItem sibling = itemAt(naive, true);
    ShortlistInput in;
    in.item = sibling;
    in.sessionItems = {gps};
    in.trip = escapeTrip();
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.rung, QStringLiteral("R0"));
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-10-02"));
}

void TstDayShortlistRungs::oneSidedTrustedBracketIsNotR1()
{
    const qint64 morning = QDateTime(QDate(2026, 10, 8), QTime(8, 0), QTimeZone::UTC)
                               .toMSecsSinceEpoch();
    const qint64 afternoon = QDateTime(QDate(2026, 10, 8), QTime(15, 0), QTimeZone::UTC)
                                 .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(afternoon),
                         {anc(1'000, morning, 0, 0, QStringLiteral("boot-a"),
                              QStringLiteral("gnss"), 250)});
    QVERIFY(sl.rung != QStringLiteral("R1"));
    QVERIFY(sl.rung != QStringLiteral("R2"));
}

void TstDayShortlistRungs::lowerUncertaintyBeatsEqualSpan()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 1'000, 0, 0, QStringLiteral("boot-a"),
                              QStringLiteral("gnss"), 10),
                          anc(2'000, wall + 3'600'000, 0, 0, QStringLiteral("boot-a"),
                              QStringLiteral("none"), 500)});
    QCOMPARE(sl.chips.size(), 2);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-10-03"));
}

QTEST_MAIN(TstDayShortlistRungs)
#include "tst_day_shortlist_rungs.moc"
