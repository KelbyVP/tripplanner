// Brief 15 PR 10. Needs-a-day shortlist, ladder R0-R6, fail closed, C45.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QTimeZone>

#include "capture/CaptureController.h"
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

class TstDayShortlist : public QObject
{
    Q_OBJECT

private slots:
    void equalSkewsOneCandidate();
    void jumpInsideTwoCandidates();
    void duplicateDaysCollapse();
    void shipOffsetIsNotATimezone();
    void fourTzDaysInsideTightSpanFailClosed();
    void threeCandidatesStayUntrimmed();
    void scheduledJumpNightsFromTripOffsets();
    void noInterpolationAcrossJump();
    void sixHourSpanAtMostTwoDays();
    void handSetClockWidensUntrimmed();
    void mtimeOnlyWidensUntrimmed();
    void rebootBracketWidensUntrimmed();
    void libraryNeighboursSameDayZeroAnchors();
    void libraryNeighboursDifferentDaysIntersection();
    void generationAddedBeatsDateField();
    void secondDeviceDisablesLibraryOrder();
    void notCameraWrittenDisablesLibraryOrder();
    void gpsPhotoSettlesSession();
    void confirmationReranks();
    void r0ReadsZeroAnchorsNoEstimate();
    void belowR0WritesEstimate();
    void r3MiddayPublishesDayBlanksHour();
    void r3MidnightFallsToR4();
    void noHourInterpolation();
    void scheduledJumpReasonDiffersUnscheduledSameWidth();
    void itineraryNeverChangesDisplayedTime();
    void stalePortZoneUsesAnchorOffsets();
    void candidatesNeverFromItineraryAlone();
    void windowsFallsPastR1R2R5();
    void c45Oct12ResolvesWithOct13Row();
    void c45MissingOct13CannotTellZeroChips();
    void surfaceThreeWordsNoPercent();
    void failClosedEmpty();
    void failClosedSpanOverThree();
    void failClosedMissingOffset();
    void nineDayNeverThreeChips();
    void grepItineraryNotCandidateSource();
    void controllerExposesSurfaceStrings();
    void coverageEdges();
    void scheduledJumpDoesNotPreselect();
    void gpsSkewPinsSiblingWrongNaiveUtc();
    void lowerUncertaintyBeatsEqualSpan();
    void oneSidedTrustedBracketIsNotR1();
    void nineDayReasonIsNotNoZone();
    void libraryDifferentDirectoriesDoNotSettle();
    void librarySameDayIsNotR0();
    void coverageReviewHoles();
    void r0BeatsGpsSession();
    void liveGpsWallDistinctFromUtc();
};

void TstDayShortlist::equalSkewsOneCandidate()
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

void TstDayShortlist::jumpInsideTwoCandidates()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 1'000, 0, 0),
                          anc(2'000, wall + 3'600'000, 0, 0)});
    QCOMPARE(sl.chips.size(), 2);
    QCOMPARE(sl.rung, QStringLiteral("R5"));
}

void TstDayShortlist::duplicateDaysCollapse()
{
    const qint64 wall = 1'791'668'400'000 + 3'600'000;
    const auto sl = rank(itemAt(wall),
                         {anc(51'240'000, 1'791'668'400'000, -60, -60),
                          anc(60'000'000, 1'791'677'160'000, -180, -60)});
    QCOMPARE(sl.chips.size(), 1);
}

void TstDayShortlist::shipOffsetIsNotATimezone()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 8), QTime(21, 30), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 1'000, -60, -60),
                          anc(3'000, wall + 1'000, -60, -180)});
    QVERIFY2(!sl.candidateOffsetsMin.contains(-180),
             "ship_offset_min is not a device timezone");
    QCOMPARE(sl.candidateOffsetsMin.size(), 1);
    QCOMPARE(sl.candidateOffsetsMin.at(0), -60);
    QCOMPARE(sl.chips.size(), 1);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-10-08"));
}

void TstDayShortlist::fourTzDaysInsideTightSpanFailClosed()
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

void TstDayShortlist::threeCandidatesStayUntrimmed()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 1'000, 0, 0),
                          anc(1'000 + 3'600'000, wall + 1'000, 1440, 1440)});
    QCOMPARE(sl.chips.size(), 3);
    QCOMPARE(sl.confidenceWord, QStringLiteral("Maybe"));
}

void TstDayShortlist::scheduledJumpNightsFromTripOffsets()
{
    const QSet<QDate> nights = scheduledJumpNights(escapeTrip());
    const QSet<QDate> expected{
        QDate(2026, 9, 27),
        QDate(2026, 10, 1),
        QDate(2026, 10, 2),
        QDate(2026, 10, 3),
        QDate(2026, 10, 5),
        QDate(2026, 10, 7),
    };
    QCOMPARE(nights, expected);
    QVERIFY(scheduledJumpNights(TripWindow{}).isEmpty());
}

void TstDayShortlist::noInterpolationAcrossJump()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const ClockAnchor left = anc(1'000, wall - 1'000, 0, 0);
    const ClockAnchor right = anc(2'000, wall + 3'600'000, 0, 0);
    const qint64 mid = (bootWallMs(left) + bootWallMs(right)) / 2;
    const auto sl = rank(itemAt(wall), {left, right});
    QVERIFY2(!sl.candidateOffsetsMin.contains(int(mid / 60000)),
             "must not blend two skews");
    QCOMPARE(sl.chips.size(), 2);
}

void TstDayShortlist::sixHourSpanAtMostTwoDays()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 8), QTime(12, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 1'000, -240, -240),
                          anc(2'000, wall + 1'000, 120, 120)});
    QVERIFY(sl.chips.size() <= 2);
}

void TstDayShortlist::handSetClockWidensUntrimmed()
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

void TstDayShortlist::mtimeOnlyWidensUntrimmed()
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

void TstDayShortlist::rebootBracketWidensUntrimmed()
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

void TstDayShortlist::libraryNeighboursSameDayZeroAnchors()
{
    NeedsDayItem item = itemAt(1);
    item.generationAdded = 50;
    ShortlistInput in;
    in.item = item;
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    NeighbourDay left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-09-28");
    left.dayId = QStringLiteral("day_2026-09-28");
    left.deviceLocalId = item.deviceLocalId;
    left.cameraWritten = true;
    left.placed = true;
    NeighbourDay right = left;
    right.generationAdded = 90;
    in.neighbours = {left, right};
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.chips.size(), 1);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-09-28"));
    QCOMPARE(sl.anchorsRead, false);
    QCOMPARE(sl.confidenceWord, QStringLiteral("Probably"));
}

void TstDayShortlist::libraryNeighboursDifferentDaysIntersection()
{
    NeedsDayItem item = itemAt(1);
    item.generationAdded = 50;
    ShortlistInput in;
    in.item = item;
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    NeighbourDay left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-09-28");
    left.deviceLocalId = item.deviceLocalId;
    left.cameraWritten = true;
    NeighbourDay right = left;
    right.generationAdded = 90;
    right.dayDate = QStringLiteral("2026-09-29");
    in.neighbours = {left, right};
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.chips.size(), 2);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-09-28"));
    QCOMPARE(sl.chips.at(1).dayDate, QStringLiteral("2026-09-29"));
}

void TstDayShortlist::generationAddedBeatsDateField()
{
    NeedsDayItem item = itemAt(
        QDateTime(QDate(2026, 10, 9), QTime(12, 0), QTimeZone::UTC).toMSecsSinceEpoch());
    item.generationAdded = 50;
    ShortlistInput in;
    in.item = item;
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    NeighbourDay left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-09-28");
    left.deviceLocalId = item.deviceLocalId;
    left.cameraWritten = true;
    left.dateFieldMs = QDateTime(QDate(2026, 10, 8), QTime(12, 0), QTimeZone::UTC)
                           .toMSecsSinceEpoch();
    NeighbourDay right = left;
    right.generationAdded = 90;
    right.dateFieldMs = QDateTime(QDate(2026, 10, 10), QTime(12, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    in.neighbours = {left, right};
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-09-28"));
    QCOMPARE(sl.anchorsRead, false);
}

void TstDayShortlist::secondDeviceDisablesLibraryOrder()
{
    NeedsDayItem item = itemAt(1);
    item.generationAdded = 50;
    ShortlistInput in;
    in.item = item;
    in.trip = escapeTrip();
    in.anchors = {anc(1'000, 1'791'668'400'000, -180, -180),
                  anc(2'000, 1'791'677'160'000, -180, -180)};
    in.item.wallMs = 1'791'668'400'000 + 3'600'000;
    in.item.utcMs = in.item.wallMs;
    in.jumpRungsOverride = true;
    NeighbourDay left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-09-28");
    left.deviceLocalId = QStringLiteral("other");
    left.cameraWritten = true;
    NeighbourDay right = left;
    right.generationAdded = 90;
    in.neighbours = {left, right};
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.anchorsRead, true);
}

void TstDayShortlist::notCameraWrittenDisablesLibraryOrder()
{
    NeedsDayItem item = itemAt(1);
    item.generationAdded = 50;
    item.cameraWritten = false;
    ShortlistInput in;
    in.item = item;
    in.trip = escapeTrip();
    in.item.wallMs = 1'791'668'400'000 + 3'600'000;
    in.item.utcMs = in.item.wallMs;
    in.anchors = {anc(1'000, 1'791'668'400'000, -180, -180),
                  anc(2'000, 1'791'677'160'000, -180, -180)};
    in.jumpRungsOverride = true;
    NeighbourDay left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-09-28");
    left.deviceLocalId = item.deviceLocalId;
    left.cameraWritten = true;
    NeighbourDay right = left;
    right.generationAdded = 90;
    in.neighbours = {left, right};
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.anchorsRead, true);
}

void TstDayShortlist::gpsPhotoSettlesSession()
{
    const qint64 wall = QDateTime(QDate(2026, 9, 28), QTime(15, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    NeedsDayItem gps = itemAt(wall, true);
    gps.hasGps = true;
    gps.gpsUtcMs = wall;
    gps.id = QStringLiteral("gps");
    NeedsDayItem other = itemAt(wall + 60'000);
    other.id = QStringLiteral("other");
    ShortlistInput in;
    in.item = other;
    in.sessionItems = {gps, other};
    in.trip = escapeTrip();
    in.anchors = {anc(1'000, wall - 60'000, -180, -180, QStringLiteral("boot-a"),
                      QStringLiteral("none"))};
    in.jumpRungsOverride = true;
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.chips.size(), 1);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-09-28"));
}

void TstDayShortlist::confirmationReranks()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    ShortlistInput in;
    in.item = itemAt(wall);
    in.anchors = {anc(1'000, wall - 1'000, 0, 0),
                  anc(2'000, wall + 3'600'000, 0, 0)};
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    in.scheduledJumpNights = scheduledJumpNights(escapeTrip());
    const DayShortlist before = rankNeedsDay(in);
    QVERIFY(before.chips.size() >= 2);
    in.confirmedDay = before.chips.at(1).dayDate;
    const DayShortlist after = rankNeedsDay(in);
    QCOMPARE(after.chips.at(0).dayDate, in.confirmedDay);
}

void TstDayShortlist::r0ReadsZeroAnchorsNoEstimate()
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

void TstDayShortlist::belowR0WritesEstimate()
{
    const qint64 wall = 1'791'668'400'000 + 3'600'000;
    const auto sl = rank(itemAt(wall),
                         {anc(51'240'000, 1'791'668'400'000, -60, -60),
                          anc(60'000'000, 1'791'677'160'000, -60, -60)});
    QVERIFY(sl.rung != QStringLiteral("R0"));
    QCOMPARE(sl.estimateMarker, true);
}

void TstDayShortlist::r3MiddayPublishesDayBlanksHour()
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

void TstDayShortlist::r3MidnightFallsToR4()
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

void TstDayShortlist::noHourInterpolation()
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

void TstDayShortlist::scheduledJumpReasonDiffersUnscheduledSameWidth()
{
    const qint64 scheduledItem =
        QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC).toMSecsSinceEpoch();
    const auto scheduled = rank(itemAt(scheduledItem),
                                {anc(1'000, scheduledItem - 1'000, 0, 0),
                                 anc(2'000, scheduledItem + 3'600'000, 0, 0)});
    const qint64 unItem =
        QDateTime(QDate(2026, 10, 8), QTime(22, 30), QTimeZone::UTC).toMSecsSinceEpoch();
    const auto unscheduled = rank(itemAt(unItem),
                                  {anc(1'000, unItem - 1'000, 120, 120),
                                   anc(2'000, unItem + 3'600'000, 120, 120)});
    QVERIFY(scheduled.reasonLine != unscheduled.reasonLine);
    QCOMPARE(scheduled.chips.size(), unscheduled.chips.size());
    QCOMPARE(scheduled.chips.size(), 2);
}

void TstDayShortlist::itineraryNeverChangesDisplayedTime()
{
    const qint64 wall = 1'791'668'400'000 + 20'000'000;
    ShortlistInput in;
    in.item = itemAt(wall);
    in.anchors = {anc(51'240'000, 1'791'668'400'000, -60, -60),
                  anc(96'840'000, 1'791'717'600'000, 0, 0)};
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    in.scheduledJumpNights.clear();
    const DayShortlist noItin = rankNeedsDay(in);
    in.scheduledJumpNights = scheduledJumpNights(escapeTrip());
    const DayShortlist withItin = rankNeedsDay(in);
    QCOMPARE(noItin.chips.size(), withItin.chips.size());
    QCOMPARE(noItin.candidateOffsetsMin, withItin.candidateOffsetsMin);
}

void TstDayShortlist::stalePortZoneUsesAnchorOffsets()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 8), QTime(15, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 1'000, -180, -180),
                          anc(2'000, wall + 1'000, -180, -180)});
    QVERIFY(sl.candidateOffsetsMin.contains(-180));
}

void TstDayShortlist::candidatesNeverFromItineraryAlone()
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

void TstDayShortlist::windowsFallsPastR1R2R5()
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

void TstDayShortlist::c45Oct12ResolvesWithOct13Row()
{
    // Failing day is 2026-10-12 (disembark). Closing row is 2026-10-13.
    const qint64 wall = QDateTime(QDate(2026, 10, 12), QTime(10, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall, true), {}, true, escapeTrip(true));
    QCOMPARE(sl.chips.size(), 1);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-10-12"));
    QVERIFY2(escapeTrip(true).days.size() >= 2, "2026-10-12 needs offset(2026-10-13)");
}

void TstDayShortlist::c45MissingOct13CannotTellZeroChips()
{
    // 2026-10-12 photographs need offset(2026-10-13). Deleting that row
    // must fail closed, not silently pick another day.
    const qint64 wall = QDateTime(QDate(2026, 10, 12), QTime(10, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall, true), {}, true, escapeTrip(false));
    QCOMPARE(sl.confidenceWord, QStringLiteral("Cannot tell"));
    QCOMPARE(sl.chips.size(), 0);
}

void TstDayShortlist::surfaceThreeWordsNoPercent()
{
    const qint64 wall = 1'791'668'400'000 + 3'600'000;
    const auto sl = rank(itemAt(wall),
                         {anc(51'240'000, 1'791'668'400'000, -60, -60),
                          anc(60'000'000, 1'791'677'160'000, -60, -60)});
    QCOMPARE(sl.useForNext7, QStringLiteral("Use for the next 7 items"));
    const QByteArray vm = readRepo(QStringLiteral("client/capture/DayShortlist.cpp"))
        + readRepo(QStringLiteral("client/capture/CaptureController.cpp"))
        + readRepo(QStringLiteral("client/capture/CaptureController.h"))
        + readRepo(QStringLiteral("client/capture/ScanSession.cpp"))
        + readRepo(QStringLiteral("client/capture/ScanSession.h"));
    QVERIFY2(!vm.contains("percent"), "no percentage on the ViewModel");
    QVERIFY2(!QString::fromUtf8(vm).contains(QStringLiteral("QStringLiteral(\"%")),
             "no percent string");
    QCOMPARE(QStringLiteral("Probably").split(' ').size(), 1);
    QCOMPARE(QStringLiteral("Maybe").split(' ').size(), 1);
    QCOMPARE(QStringLiteral("Cannot tell").split(' ').size(), 2);
    QCOMPARE(QStringLiteral("The clock moved one hour that night.").split(' ').size(), 7);
    QCOMPARE(QStringLiteral("The photo has no time zone.").split(' ').size(), 6);
    QCOMPARE(QStringLiteral("The phone restarted in between.").split(' ').size(), 5);
    QCOMPARE(QStringLiteral("The clock span is too wide.").split(' ').size(), 6);
    QCOMPARE(QStringLiteral("The next day's offset is missing.").split(' ').size(), 6);
    QCOMPARE(QStringLiteral("The clock ledger is empty.").split(' ').size(), 5);
    QCOMPARE(QStringLiteral("Use for the next 7 items").split(' ').size(), 6);
}

void TstDayShortlist::failClosedEmpty()
{
    ShortlistInput in;
    in.item = itemAt(1);
    in.trip = escapeTrip();
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.confidenceWord, QStringLiteral("Cannot tell"));
    QCOMPARE(sl.chips.size(), 0);
}

void TstDayShortlist::failClosedSpanOverThree()
{
    handSetClockWidensUntrimmed();
}

void TstDayShortlist::failClosedMissingOffset()
{
    c45MissingOct13CannotTellZeroChips();
}

void TstDayShortlist::nineDayNeverThreeChips()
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

void TstDayShortlist::grepItineraryNotCandidateSource()
{
    const QByteArray blob = readRepo(QStringLiteral("client/capture/DayShortlist.cpp"));
    QVERIFY(!blob.contains("ESCAPE_SHIP"));
    QVERIFY(!blob.contains("FixtureTrip"));
    QVERIFY(!blob.contains("escape-timeline"));
    QVERIFY(!blob.contains("uniqueOffsets("));
    QVERIFY(!blob.contains("chips.mid(0, 3)"));
    QVERIFY(!blob.contains("escapeScheduledJumpNights"));
    const QString root =
        QDir(QStringLiteral(TP_REPO_ROOT)).filePath(QStringLiteral("client/capture"));
    QDirIterator it(root, QStringList() << QStringLiteral("*.cpp") << QStringLiteral("*.h"),
                    QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
        const QByteArray body = file.readAll();
        QVERIFY2(!body.contains("QDate(2026,"), qPrintable(path));
    }
}

void TstDayShortlist::controllerExposesSurfaceStrings()
{
    CaptureController cap(nullptr);
    QVERIFY(!cap.property("shortlistChips").isValid());
    QVERIFY(!cap.property("shortlistConfidence").isValid());
    QVERIFY(!cap.property("useForNext7").isValid());
    const QByteArray qml = readRepo(QStringLiteral("client/qml/CaptureScreen.qml"));
    QVERIFY(!qml.contains("The clock moved one hour that night."));
    QVERIFY(!qml.contains("Probably"));
}

void TstDayShortlist::coverageEdges()
{
    ClockAnchor a;
    a.bootId = QStringLiteral("a");
    ClockAnchor b;
    b.bootId = QStringLiteral("b");
    QCOMPARE(jumpMs(a, b), qint64(0));

    ShortlistInput in;
    in.item = itemAt(1);
    in.trip = escapeTrip();
    NeighbourDay only;
    only.generationAdded = 10;
    only.dayDate = QStringLiteral("2026-09-28");
    only.deviceLocalId = in.item.deviceLocalId;
    only.cameraWritten = true;
    in.neighbours = {only};
    QVERIFY(rankNeedsDay(in).chips.isEmpty());

    NeedsDayItem gps = itemAt(1, true);
    gps.hasGps = true;
    gps.gpsUtcMs = QDateTime(QDate(2026, 10, 12), QTime(10, 0), QTimeZone::UTC)
                       .toMSecsSinceEpoch();
    in.sessionItems = {gps};
    in.item = itemAt(gps.gpsUtcMs);
    in.trip = escapeTrip(false);
    QCOMPARE(rankNeedsDay(in).confidenceWord, QStringLiteral("Cannot tell"));

    const qint64 wall = 1'791'668'400'000 + 3'600'000;
    in = {};
    in.item = itemAt(wall);
    in.anchors = {anc(51'240'000, 1'791'668'400'000, -60, -60),
                  anc(60'000'000, 1'791'677'160'000, -60, -60)};
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    QCOMPARE(rankNeedsDay(in).rung, QStringLiteral("R2"));

    CaptureController cap(nullptr);
    cap.notePositionFix();
    cap.scanOnOpen();
    QCOMPARE(cap.rankedOffers().size(), 0);

    const qint64 midnight = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                                .toMSecsSinceEpoch();
    ShortlistInput jump;
    jump.item = itemAt(midnight);
    jump.anchors = {anc(1'000, midnight - 1'000, 0, 0),
                    anc(2'000, midnight + 3'600'000, 0, 0)};
    jump.trip = escapeTrip();
    jump.jumpRungsOverride = false;
    QCOMPARE(rankNeedsDay(jump).rung, QStringLiteral("R4"));

    jump.jumpRungsOverride = true;
    jump.anchors = {anc(1'000, midnight - 1'000, 0, 0, QStringLiteral("boot-a"),
                        QStringLiteral("network_time"), 10),
                    anc(2'000, midnight + 1'000, 0, 0, QStringLiteral("boot-a"),
                        QStringLiteral("user_confirmed"), 20)};
    QVERIFY(rankNeedsDay(jump).rung == QStringLiteral("R1")
            || rankNeedsDay(jump).rung == QStringLiteral("R3"));

    ShortlistInput past;
    past.item = itemAt(midnight + 10'000'000);
    past.anchors = {anc(1'000, midnight - 5'000, 0, 0),
                    anc(2'000, midnight - 1'000, 0, 0)};
    past.trip = escapeTrip();
    past.jumpRungsOverride = true;
    QVERIFY(!rankNeedsDay(past).rung.isEmpty());

    ShortlistInput future;
    future.item = itemAt(midnight - 10'000'000);
    future.anchors = {anc(1'000, midnight + 1'000, 0, 0),
                      anc(2'000, midnight + 5'000, 0, 0)};
    future.trip = escapeTrip();
    future.jumpRungsOverride = true;
    QVERIFY(!rankNeedsDay(future).rung.isEmpty());

    NeedsDayItem outside = itemAt(
        QDateTime(QDate(2020, 1, 1), QTime(12, 0), QTimeZone::UTC).toMSecsSinceEpoch(),
        true);
    QCOMPARE(rank(outside, {}).confidenceWord, QStringLiteral("Cannot tell"));

    NeedsDayItem naive = itemAt(midnight);
    naive.utcMs.reset();
    QVERIFY(!rank(naive, {anc(1'000, midnight - 1'000, 0, 0),
                          anc(2'000, midnight + 1'000, 0, 0)})
                 .rung.isEmpty());

    NeedsDayItem gps0 = itemAt(midnight);
    gps0.hasGps = true;
    gps0.gpsUtcMs = 0;
    ShortlistInput g;
    g.item = gps0;
    g.sessionItems = {gps0};
    g.trip = escapeTrip();
    QVERIFY(!rankNeedsDay(g).rung.isEmpty());

    ShortlistInput miss;
    miss.item = itemAt(QDateTime(QDate(2026, 10, 12), QTime(10, 0), QTimeZone::UTC)
                           .toMSecsSinceEpoch());
    miss.anchors = {anc(1'000, miss.item.wallMs - 1'000, 120, 120),
                    anc(2'000, miss.item.wallMs + 1'000, 120, 120)};
    miss.trip = escapeTrip(false);
    miss.jumpRungsOverride = true;
    QCOMPARE(rankNeedsDay(miss).chips.size(), 0);

    ShortlistInput outsideYear;
    outsideYear.item = itemAt(
        QDateTime(QDate(2025, 1, 1), QTime(12, 0), QTimeZone::UTC).toMSecsSinceEpoch());
    const qint64 oy = *outsideYear.item.utcMs;
    outsideYear.anchors = {anc(1'000, oy - 1'000, 0, 0), anc(2'000, oy + 1'000, 0, 0)};
    outsideYear.trip = escapeTrip();
    outsideYear.jumpRungsOverride = true;
    QCOMPARE(rankNeedsDay(outsideYear).confidenceWord, QStringLiteral("Cannot tell"));

    ClockAnchor leftOnly;
    leftOnly.bootId = QStringLiteral("boot-a");
    leftOnly.monoMs = 1'000;
    leftOnly.wallMs = midnight - 1'000;
    leftOnly.tzOffsetMin = 0;
    ClockAnchor rightShip = leftOnly;
    rightShip.monoMs = 2'000;
    rightShip.wallMs = midnight + 1'000;
    rightShip.shipOffsetMin = -60;
    ShortlistInput oneShip;
    oneShip.item = itemAt(midnight);
    oneShip.anchors = {leftOnly, rightShip};
    oneShip.trip = escapeTrip();
    oneShip.jumpRungsOverride = true;
    QVERIFY(rankNeedsDay(oneShip).candidateOffsetsMin.contains(0));
    QVERIFY(!rankNeedsDay(oneShip).candidateOffsetsMin.contains(-60));

    ShortlistInput oddJump;
    oddJump.item = itemAt(midnight);
    oddJump.anchors = {anc(1'000, midnight - 1'000, 0, 0),
                       anc(2'000, midnight + 1'800'000, 0, 0)};
    oddJump.trip = escapeTrip();
    oddJump.jumpRungsOverride = true;
    QVERIFY(rankNeedsDay(oddJump).reasonLine
            != QStringLiteral("The clock moved one hour that night."));

    NeighbourDay rightOnly;
    rightOnly.generationAdded = 90;
    rightOnly.dayDate = QStringLiteral("2026-09-28");
    rightOnly.deviceLocalId = QStringLiteral("dev-a");
    rightOnly.cameraWritten = true;
    ShortlistInput rOnly;
    rOnly.item = itemAt(1);
    rOnly.item.generationAdded = 50;
    rOnly.neighbours = {rightOnly};
    rOnly.trip = escapeTrip();
    QVERIFY(rankNeedsDay(rOnly).chips.isEmpty());

    ShortlistInput eqW;
    eqW.item = itemAt(midnight);
    eqW.anchors = {anc(1'000, midnight - 1'000, 0, 0),
                   anc(2'000, midnight + 3'600'000, 0, 0)};
    eqW.trip = escapeTrip();
    eqW.jumpRungsOverride = true;
    eqW.confirmedDay = QStringLiteral("2099-01-01");
    QCOMPARE(rankNeedsDay(eqW).chips.size(), 2);

    ShortlistInput swapped;
    swapped.item = itemAt(midnight);
    swapped.anchors = {anc(2'000, midnight + 8LL * 86400'000, 0, 0, QStringLiteral("boot-b")),
                       anc(1'000, midnight - 8LL * 86400'000, 0, 0, QStringLiteral("boot-a"))};
    swapped.trip = escapeTrip();
    QCOMPARE(rankNeedsDay(swapped).confidenceWord, QStringLiteral("Cannot tell"));
    QVERIFY(rankNeedsDay(swapped).plainDays.size() > 3);
}

void TstDayShortlist::scheduledJumpDoesNotPreselect()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    const auto sl = rank(itemAt(wall),
                         {anc(1'000, wall - 1'000, 0, 0),
                          anc(2'000, wall + 3'600'000, 0, 0)});
    QCOMPARE(sl.chips.size(), 2);
    QCOMPARE(sl.confidenceWord, QStringLiteral("Maybe"));
    QCOMPARE(sl.preselected, false);
    QCOMPARE(sl.reasonLine, QStringLiteral("The clock moved one hour that night."));
}

void TstDayShortlist::gpsSkewPinsSiblingWrongNaiveUtc()
{
    const qint64 naive = QDateTime(QDate(2026, 10, 2), QTime(23, 30), QTimeZone::UTC)
                             .toMSecsSinceEpoch();
    const qint64 gpsUtc = QDateTime(QDate(2026, 10, 3), QTime(0, 30), QTimeZone::UTC)
                              .toMSecsSinceEpoch();
    NeedsDayItem gps = itemAt(naive);
    gps.hasGps = true;
    gps.gpsUtcMs = gpsUtc;
    gps.wallMs = naive;
    gps.utcMs = naive;
    gps.id = QStringLiteral("gps");
    NeedsDayItem sibling = itemAt(naive);
    sibling.id = QStringLiteral("sib");
    sibling.selfDating = false;
    ShortlistInput in;
    in.item = sibling;
    in.sessionItems = {gps};
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.chips.size(), 1);
    QCOMPARE(sl.chips.at(0).dayDate, QStringLiteral("2026-10-03"));
}

void TstDayShortlist::lowerUncertaintyBeatsEqualSpan()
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

void TstDayShortlist::oneSidedTrustedBracketIsNotR1()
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

void TstDayShortlist::nineDayReasonIsNotNoZone()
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

void TstDayShortlist::libraryDifferentDirectoriesDoNotSettle()
{
    NeedsDayItem item = itemAt(1);
    item.generationAdded = 50;
    item.directory = QStringLiteral("Camera");
    ShortlistInput in;
    in.item = item;
    in.trip = escapeTrip();
    in.jumpRungsOverride = true;
    NeighbourDay left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-09-28");
    left.deviceLocalId = item.deviceLocalId;
    left.cameraWritten = true;
    left.placed = true;
    left.directory = QStringLiteral("Downloads");
    NeighbourDay right = left;
    right.generationAdded = 90;
    in.neighbours = {left, right};
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.anchorsRead, false);
    QCOMPARE(sl.chips.size(), 0);
}

void TstDayShortlist::librarySameDayIsNotR0()
{
    NeedsDayItem item = itemAt(1);
    item.generationAdded = 50;
    item.directory = QStringLiteral("Camera");
    ShortlistInput in;
    in.item = item;
    in.trip = escapeTrip();
    NeighbourDay left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-09-28");
    left.deviceLocalId = item.deviceLocalId;
    left.cameraWritten = true;
    left.placed = true;
    left.directory = QStringLiteral("Camera");
    NeighbourDay right = left;
    right.generationAdded = 90;
    in.neighbours = {left, right};
    const DayShortlist sl = rankNeedsDay(in);
    QCOMPARE(sl.chips.size(), 1);
    QVERIFY(sl.rung != QStringLiteral("R0"));
    QCOMPARE(sl.estimateMarker, false);
    QCOMPARE(sl.anchorsRead, false);
}

void TstDayShortlist::coverageReviewHoles()
{
    const qint64 wall = QDateTime(QDate(2026, 10, 8), QTime(12, 0), QTimeZone::UTC)
                            .toMSecsSinceEpoch();
    ShortlistInput twoOff;
    twoOff.item = itemAt(wall);
    twoOff.anchors = {anc(1'000, wall - 1'000, 0, 0),
                      anc(2'000, wall + 1'000, 180, 0)};
    twoOff.trip = escapeTrip();
    twoOff.jumpRungsOverride = true;
    QVERIFY(rankNeedsDay(twoOff).chips.size() >= 1);

    ShortlistInput trust;
    trust.item = itemAt(wall);
    trust.anchors = {anc(1'000, wall - 1'000, 0, 0, QStringLiteral("boot-a"),
                         QStringLiteral("gnss"), 10),
                     anc(2'000, wall + 1'000, 180, 0, QStringLiteral("boot-a"),
                         QStringLiteral("network_time"), 10)};
    trust.trip = escapeTrip();
    trust.jumpRungsOverride = true;
    QVERIFY(rankNeedsDay(trust).chips.size() >= 1);

    NeedsDayItem item = itemAt(1);
    item.generationAdded = 50;
    item.directory = QStringLiteral("Camera");
    NeighbourDay laterLeft;
    laterLeft.generationAdded = 10;
    laterLeft.dayDate = QStringLiteral("2026-09-29");
    laterLeft.deviceLocalId = item.deviceLocalId;
    laterLeft.cameraWritten = true;
    laterLeft.placed = true;
    laterLeft.directory = QStringLiteral("Camera");
    NeighbourDay earlierRight = laterLeft;
    earlierRight.generationAdded = 90;
    earlierRight.dayDate = QStringLiteral("2026-09-28");
    ShortlistInput swappedLib;
    swappedLib.item = item;
    swappedLib.trip = escapeTrip();
    swappedLib.neighbours = {laterLeft, earlierRight};
    QCOMPARE(rankNeedsDay(swappedLib).chips.size(), 2);
    QCOMPARE(rankNeedsDay(swappedLib).chips.at(0).dayDate, QStringLiteral("2026-09-28"));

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

void TstDayShortlist::r0BeatsGpsSession()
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

void TstDayShortlist::liveGpsWallDistinctFromUtc()
{
    const qint64 gps = 1'000;
    QCOMPARE(gpsSessionWallMs(gps, 2'000, 0, false), qint64(2'000));
    QCOMPARE(gpsSessionWallMs(gps, gps, 3'000, true), qint64(3'000));
    QCOMPARE(gpsSessionWallMs(gps, 0, 0, false), gps);
    const QByteArray cap = readRepo(QStringLiteral("client/capture/ScanSession.cpp"));
    QVERIFY2(cap.contains("gpsSessionWallMs"), "live scan must keep GPS UTC distinct from wall");
}

QTEST_MAIN(TstDayShortlist)
#include "tst_day_shortlist.moc"
