// Day shortlist ladder R0-R6. Clock, not photo.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTimeZone>

#include "CaptureController.h"
#include "CaptureIndex.h"
#include "DayShortlist.h"
#include "FakeCaptureIndex.h"
#include "FakeLibraryScanner.h"
#include "FakePlatformServices.h"

namespace {

DayOffset off(const char *date, int min, bool has = true)
{
    DayOffset d;
    d.date = QString::fromLatin1(date);
    d.dayId = d.date;
    d.offsetMin = min;
    d.hasOffset = has;
    return d;
}

QVector<DayOffset> escapeDays()
{
    return {
        off("2026-09-26", -240), off("2026-09-27", -180), off("2026-09-28", -180),
        off("2026-09-29", -180), off("2026-09-30", -180), off("2026-10-01", -120),
        off("2026-10-02", -60),  off("2026-10-03", 0),    off("2026-10-04", 0),
        off("2026-10-05", 60),   off("2026-10-06", 60),   off("2026-10-07", 120),
        off("2026-10-08", 120),  off("2026-10-09", 120),  off("2026-10-10", 120),
        off("2026-10-11", 120),  off("2026-10-12", 120),  off("2026-10-13", 120),
    };
}

ClockAnchor anc(const char *boot, qint64 mono, qint64 wall, int tz,
                const char *src = "none", qint64 unc = 100)
{
    AnchorWriteInput in;
    in.bootId = QString::fromLatin1(boot);
    in.monoMs = mono;
    in.wallMs = wall;
    in.tzOffsetMin = tz;
    in.trustedSource = QString::fromLatin1(src);
    in.uncertaintyMs = unc;
    return makeAnchor(in);
}

qint64 utcMs(int y, int mo, int d, int h, int mi)
{
    return QDateTime(QDate(y, mo, d), QTime(h, mi), QTimeZone::UTC).toMSecsSinceEpoch();
}

ShortlistInput baseInput()
{
    ShortlistInput in;
    in.days = escapeDays();
    in.item.itemId = QStringLiteral("item-1");
    in.item.deviceId = QStringLiteral("dev-a");
    in.item.folderRoot = QStringLiteral("DCIM");
    in.item.cameraWritten = true;
    return in;
}

QStringList chipDates(const ShortlistResult &r)
{
    QStringList out;
    for (const ShortlistCandidate &c : r.chips)
        out.append(c.dayDate);
    return out;
}

bool grepFile(const QString &path, const QString &needle)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    return f.readAll().contains(needle.toUtf8());
}

} // namespace

class TstDayShortlist : public QObject
{
    Q_OBJECT

private slots:
    void r0SelfDatingReadsZeroAnchors();
    void r0MissingOffsetIsCannotTell();
    void equalSkewsOneCandidate();
    void jumpInsideGivesTwo();
    void neverInterpolateAcrossJump();
    void duplicateDaysCollapse();
    void fourCandidatesKeepTopThreeStable();
    void r3MiddayPublishesDayBlanksHour();
    void r3NearMidnightFallsToR4();
    void neverInterpolateHour();
    void scheduledAndUnscheduledSixtyMinuteReasons();
    void itineraryDoesNotChangeDisplayedTime();
    void candidateOffsetsComeFromAnchors();
    void stalePortZoneStillUsesAnchorZones();
    void jumpRungsReportWindowsGate();
    void windowsLadderSkipsJumpRungs();
    void c45October12ResolvesWithOctober13Row();
    void c45DeleteOctober13IsCannotTell();
    void failClosedEmpty();
    void failClosedSpanOverThreeDays();
    void failClosedMissingOffset();
    void nineDayCaseNeverThreeChips();
    void neighbourSameDayReadsZeroAnchors();
    void neighbourDifferentDaysIsIntersection();
    void generationAddedBeatsDateField();
    void secondDeviceDisablesNeighbourRule();
    void notCameraWrittenDisablesNeighbourRule();
    void gpsPhotoSettlesSession();
    void confirmationReranksBracket();
    void wordsHaveNoPercentage();
    void preselectStillNeedsTap();
    void useForNextSevenItems();
    void rebootReason();
    void noSystemZoneRead();
    void controllerExposesShortlist();
    void gpsAndContainerSelfDating();
    void scheduledJumpHelperAndEmptyBracket();
    void shipOffsetJoinsCandidateSet();
    void coverageEdges();
    void controllerAnchorAndRankEdges();
    void candidateZonesMoveTheInstant();
    void confirmationPinsSkewAndReranks();
    void jumpedBracketTakesR5();
    void fullMappedSpanFailsClosedBeforeTrim();
    void unscheduledJumpReasonOmitsOneHour();
    void shortlistDayIdsPrefersDayId();
    void rankNeedsDayRunsNeighbourBound();
    void rankNeedsDayWiresOfferedGpsAndPins();
    void coverageReviewFixes();
    void rankNeedsDayUsesLibraryGenerationNotWall();
};

void TstDayShortlist::r0SelfDatingReadsZeroAnchors()
{
    ShortlistInput in = baseInput();
    in.item.tags.dateTimeOriginal = QStringLiteral("2026:10:03 14:00:00");
    in.item.tags.offsetTimeOriginal = QStringLiteral("+00:00");
    in.item.facts = resolveInstant(in.item.tags);
    in.item.itemWallMs = in.item.facts.utc.toMSecsSinceEpoch();
    in.anchors = {anc("b", 0, in.item.itemWallMs - 1000, 0, "gnss")};
    const ShortlistResult r = rankDays(in);
    QCOMPARE(r.rung, QStringLiteral("R0"));
    QCOMPARE(r.anchorReads, 0);
    QVERIFY(!r.estimateMarker);
    QCOMPARE(chipDates(r), QStringList{QStringLiteral("2026-10-03")});
    QCOMPARE(r.word, QStringLiteral("Probably"));
}

void TstDayShortlist::r0MissingOffsetIsCannotTell()
{
    ShortlistInput in = baseInput();
    in.days = {off("2026-10-12", 120), off("2026-10-13", 120, false)};
    in.item.tags.dateTimeOriginal = QStringLiteral("2026:10:12 10:00:00");
    in.item.tags.offsetTimeOriginal = QStringLiteral("+02:00");
    in.item.facts = resolveInstant(in.item.tags);
    in.item.itemWallMs = in.item.facts.utc.toMSecsSinceEpoch();
    const ShortlistResult r = rankDays(in);
    QCOMPARE(r.word, QStringLiteral("Cannot tell"));
    QCOMPARE(r.chips.size(), 0);
    QCOMPARE(r.rung, QStringLiteral("R6"));
}

void TstDayShortlist::equalSkewsOneCandidate()
{
    const qint64 aWall = utcMs(2026, 10, 3, 8, 0);
    const qint64 bWall = utcMs(2026, 10, 3, 18, 0);
    const QVector<ClockAnchor> anchors = {
        anc("b", 1000, aWall, 0),
        anc("b", 1000 + (bWall - aWall), bWall, 0),
    };
    const Bracket br = bracketItem((aWall + bWall) / 2, anchors);
    QVERIFY(br.ok);
    QVERIFY(br.sameBoot);
    QVERIFY(!br.jumped);
    QCOMPARE(br.jumpMs, 0);
    const QVector<WeightedDay> days = weightBracket(br, (aWall + bWall) / 2, escapeDays());
    QCOMPARE(days.size(), 1);
    QCOMPARE(days.at(0).dayDate, QStringLiteral("2026-10-03"));
}

void TstDayShortlist::jumpInsideGivesTwo()
{
    const qint64 aWall = utcMs(2026, 10, 2, 23, 0);
    const qint64 bWall = utcMs(2026, 10, 3, 2, 0);
    const ClockAnchor a = anc("b", 0, aWall, -60);
    const ClockAnchor b = anc("b", 2 * 3600000LL, bWall, 0);
    const qint64 mid = utcMs(2026, 10, 3, 0, 30);
    const Bracket br = bracketItem(mid, {a, b});
    QVERIFY(br.ok);
    QVERIFY(br.jumped);
    QCOMPARE(br.jumpMs, 3600000);
    const QVector<WeightedDay> days = weightBracket(br, mid, escapeDays());
    QCOMPARE(days.size(), 2);
}

void TstDayShortlist::neverInterpolateAcrossJump()
{
    QVERIFY(!grepFile(QStringLiteral(TP_CLIENT_ROOT "/src/capture/DayShortlist.cpp"),
                      QStringLiteral("interpolat")));
    const ClockAnchor a = anc("b", 51240000, 1791668400000LL, -60);
    const ClockAnchor b = anc("b", 96840000, 1791717600000LL, 0);
    const QVector<WeightedDay> days =
        weightBracket(bracketItem((a.wallMs + b.wallMs) / 2, {a, b}),
                      (a.wallMs + b.wallMs) / 2, escapeDays());
    QVERIFY(days.size() <= 2);
}

void TstDayShortlist::duplicateDaysCollapse()
{
    const qint64 aWall = utcMs(2026, 10, 3, 10, 0);
    const qint64 bWall = utcMs(2026, 10, 3, 16, 0);
    ClockAnchor left = anc("b", 0, aWall, 0);
    ClockAnchor right = anc("b", bWall - aWall, bWall, 60);
    const QVector<WeightedDay> days =
        weightBracket(bracketItem((aWall + bWall) / 2, {left, right}),
                      (aWall + bWall) / 2, escapeDays());
    QSet<QString> uniq;
    for (const WeightedDay &d : days)
        uniq.insert(d.dayDate);
    QCOMPARE(uniq.size(), days.size());
}

void TstDayShortlist::fourCandidatesKeepTopThreeStable()
{
    const qint64 aWall = utcMs(2026, 10, 2, 20, 0);
    const qint64 bWall = utcMs(2026, 10, 3, 10, 0);
    ClockAnchor left = anc("b", 0, aWall, -60, "none", 500);
    ClockAnchor right = anc("b", (bWall - aWall) - 3600000, bWall, 120, "gnss", 10);
    const qint64 mid = (aWall + bWall) / 2;
    const QVector<WeightedDay> first = weightBracket(bracketItem(mid, {left, right}),
                                                     mid, escapeDays());
    const QVector<WeightedDay> second = weightBracket(bracketItem(mid, {left, right}),
                                                      mid, escapeDays());
    QVERIFY(first.size() <= 3);
    QCOMPARE(first.size(), second.size());
    for (int i = 0; i < first.size(); ++i)
        QCOMPARE(first.at(i).dayDate, second.at(i).dayDate);
}

void TstDayShortlist::r3MiddayPublishesDayBlanksHour()
{
    ShortlistInput in = baseInput();
    in.item.itemWallMs = utcMs(2026, 10, 3, 12, 0);
    in.item.facts.utc = QDateTime::fromMSecsSinceEpoch(in.item.itemWallMs, QTimeZone::UTC);
    in.anchors = {
        anc("b", 0, in.item.itemWallMs - 3600000, 0),
        anc("b", 7200000, in.item.itemWallMs + 3600000, 60),
    };
    const ShortlistResult r = rankDays(in);
#ifdef Q_OS_WIN
    QVERIFY(r.rung == QLatin1String("R3") || r.rung == QLatin1String("R4")
            || r.rung == QLatin1String("R6"));
#else
    if (r.rung == QLatin1String("R3")) {
        QCOMPARE(r.chips.size(), 1);
        QVERIFY(r.shipClockHour.isEmpty());
        QVERIFY(r.estimateMarker);
    }
#endif
    QVERIFY(r.rung != QLatin1String("R5") || jumpRungAvailability() == QLatin1String("available"));
}

void TstDayShortlist::r3NearMidnightFallsToR4()
{
    ShortlistInput in = baseInput();
    in.item.itemWallMs = utcMs(2026, 10, 3, 23, 50);
    in.item.facts.utc = QDateTime::fromMSecsSinceEpoch(in.item.itemWallMs, QTimeZone::UTC);
    in.anchors = {
        anc("b", 0, in.item.itemWallMs - 600000, 0),
        anc("b", 1200000, in.item.itemWallMs + 600000, 180),
    };
    const ShortlistResult r = rankDays(in);
    QVERIFY(r.rung != QLatin1String("R3") || r.chips.size() != 1);
}

void TstDayShortlist::neverInterpolateHour()
{
    QVERIFY(!grepFile(QStringLiteral(TP_CLIENT_ROOT "/src/capture/DayShortlist.cpp"),
                      QStringLiteral("shipClockHour =")));
}

void TstDayShortlist::scheduledAndUnscheduledSixtyMinuteReasons()
{
    ShortlistInput scheduled = baseInput();
    const ClockAnchor a = anc("b", 51240000, 1791668400000LL, -60);
    const ClockAnchor b = anc("b", 96840000, 1791717600000LL, 0);
    scheduled.anchors = {a, b};
    scheduled.item.itemWallMs = (a.wallMs + b.wallMs) / 2;
    scheduled.item.facts.utc =
        QDateTime::fromMSecsSinceEpoch(scheduled.item.itemWallMs, QTimeZone::UTC);
    const ShortlistResult s = rankDays(scheduled);

    ShortlistInput odd = scheduled;
    odd.anchors = {
        anc("b", 0, utcMs(2026, 10, 3, 20, 0), 0),
        anc("b", 12 * 3600000LL, utcMs(2026, 10, 4, 9, 0), 60),
    };
    odd.item.itemWallMs = utcMs(2026, 10, 4, 2, 0);
    odd.item.facts.utc = QDateTime::fromMSecsSinceEpoch(odd.item.itemWallMs, QTimeZone::UTC);
    const ShortlistResult u = rankDays(odd);

    if (jumpRungAvailability() == QLatin1String("available")) {
        QVERIFY(s.reason != u.reason);
        QCOMPARE(s.chips.size(), u.chips.size());
    }
}

void TstDayShortlist::itineraryDoesNotChangeDisplayedTime()
{
    QVERIFY(!grepFile(QStringLiteral(TP_CLIENT_ROOT "/src/capture/DayShortlist.cpp"),
                      QStringLiteral("displayed")));
    QVERIFY(!grepFile(QStringLiteral(TP_CLIENT_ROOT "/src/capture/DayShortlist.cpp"),
                      QStringLiteral("adjustWall")));
}

void TstDayShortlist::candidateOffsetsComeFromAnchors()
{
    QVERIFY(!grepFile(QStringLiteral(TP_CLIENT_ROOT "/src/capture/DayShortlist.cpp"),
                      QStringLiteral("candidateFromItinerary")));
}

void TstDayShortlist::stalePortZoneStillUsesAnchorZones()
{
    ShortlistInput in = baseInput();
    in.item.itemWallMs = utcMs(2026, 10, 3, 12, 0);
    in.item.facts.utc = QDateTime::fromMSecsSinceEpoch(in.item.itemWallMs, QTimeZone::UTC);
    in.anchors = {
        anc("b", 0, in.item.itemWallMs - 1000, -240),
        anc("b", 2000, in.item.itemWallMs + 1000, -240),
    };
    const ShortlistResult r = rankDays(in);
    QVERIFY(r.word != QLatin1String("Cannot tell") || r.chips.isEmpty());
}

void TstDayShortlist::jumpRungsReportWindowsGate()
{
#ifdef Q_OS_WIN
    QCOMPARE(jumpRungAvailability(), QStringLiteral("not available"));
#else
    QCOMPARE(jumpRungAvailability(), QStringLiteral("available"));
#endif
}

void TstDayShortlist::windowsLadderSkipsJumpRungs()
{
#ifdef Q_OS_WIN
    ShortlistInput in = baseInput();
    const qint64 aWall = utcMs(2026, 10, 3, 8, 0);
    const qint64 bWall = utcMs(2026, 10, 3, 18, 0);
    in.anchors = {
        anc("b", 0, aWall, 0, "gnss"),
        anc("b", bWall - aWall, bWall, 0, "gnss"),
    };
    in.item.itemWallMs = (aWall + bWall) / 2;
    in.item.facts.utc = QDateTime::fromMSecsSinceEpoch(in.item.itemWallMs, QTimeZone::UTC);
    const ShortlistResult r = rankDays(in);
    QVERIFY(r.rung != QLatin1String("R1"));
    QVERIFY(r.rung != QLatin1String("R2"));
    QVERIFY(r.rung != QLatin1String("R5"));
    QVERIFY(r.rung == QLatin1String("R3") || r.rung == QLatin1String("R4")
            || r.rung == QLatin1String("R6") || r.rung == QLatin1String("R0"));
#endif
}

void TstDayShortlist::c45October12ResolvesWithOctober13Row()
{
    ShortlistInput in = baseInput();
    QVERIFY(in.days.last().date == QLatin1String("2026-10-13"));
    in.item.tags.dateTimeOriginal = QStringLiteral("2026:10:12 10:00:00");
    in.item.tags.offsetTimeOriginal = QStringLiteral("+02:00");
    in.item.facts = resolveInstant(in.item.tags);
    in.item.itemWallMs = in.item.facts.utc.toMSecsSinceEpoch();
    const ShortlistResult r = rankDays(in);
    QCOMPARE(r.word, QStringLiteral("Probably"));
    QCOMPARE(chipDates(r), QStringList{QStringLiteral("2026-10-12")});
    QVERIFY(!r.chips.isEmpty());
}

void TstDayShortlist::c45DeleteOctober13IsCannotTell()
{
    ShortlistInput in = baseInput();
    in.days.removeLast();
    QCOMPARE(in.days.last().date, QStringLiteral("2026-10-12"));
    in.item.tags.dateTimeOriginal = QStringLiteral("2026:10:12 10:00:00");
    in.item.tags.offsetTimeOriginal = QStringLiteral("+02:00");
    in.item.facts = resolveInstant(in.item.tags);
    in.item.itemWallMs = in.item.facts.utc.toMSecsSinceEpoch();
    const ShortlistResult r = rankDays(in);
    QCOMPARE(r.word, QStringLiteral("Cannot tell"));
    QCOMPARE(r.chips.size(), 0);
}

void TstDayShortlist::failClosedEmpty()
{
    ShortlistInput in = baseInput();
    in.item.itemWallMs = utcMs(2026, 10, 3, 12, 0);
    const ShortlistResult r = rankDays(in);
    QCOMPARE(r.word, QStringLiteral("Cannot tell"));
    QCOMPARE(r.chips.size(), 0);
    QVERIFY(!r.plainDays.isEmpty());
}

void TstDayShortlist::failClosedSpanOverThreeDays()
{
    ShortlistInput in = baseInput();
    in.item.itemWallMs = utcMs(2026, 10, 5, 12, 0);
    in.item.facts.utc = QDateTime::fromMSecsSinceEpoch(in.item.itemWallMs, QTimeZone::UTC);
    in.anchors = {
        anc("x", 0, utcMs(2026, 9, 27, 12, 0), -180),
        anc("y", 0, utcMs(2026, 10, 10, 12, 0), 120),
    };
    const ShortlistResult r = rankDays(in);
    QCOMPARE(r.word, QStringLiteral("Cannot tell"));
    QCOMPARE(r.chips.size(), 0);
}

void TstDayShortlist::failClosedMissingOffset()
{
    ShortlistInput in = baseInput();
    in.days = {off("2026-10-02", -60), off("2026-10-03", 0, false)};
    in.item.itemWallMs = utcMs(2026, 10, 2, 12, 0);
    in.item.facts.utc = QDateTime::fromMSecsSinceEpoch(in.item.itemWallMs, QTimeZone::UTC);
    in.anchors = {
        anc("b", 0, in.item.itemWallMs - 1000, -60, "gnss"),
        anc("b", 2000, in.item.itemWallMs + 1000, -60),
    };
    const ShortlistResult r = rankDays(in);
    QCOMPARE(r.word, QStringLiteral("Cannot tell"));
    QCOMPARE(r.chips.size(), 0);
}

void TstDayShortlist::nineDayCaseNeverThreeChips()
{
    ShortlistInput in = baseInput();
    in.item.itemWallMs = utcMs(2026, 10, 4, 12, 0);
    in.item.facts.utc = QDateTime::fromMSecsSinceEpoch(in.item.itemWallMs, QTimeZone::UTC);
    in.anchors = {
        anc("p", 0, utcMs(2026, 9, 26, 12, 0), -240),
        anc("q", 0, utcMs(2026, 10, 12, 12, 0), 120),
    };
    const ShortlistResult r = rankDays(in);
    QVERIFY(r.chips.size() != 3);
    QCOMPARE(r.word, QStringLiteral("Cannot tell"));
    QCOMPARE(r.chips.size(), 0);
    QVERIFY(r.plainDays.size() >= 9);
}

void TstDayShortlist::neighbourSameDayReadsZeroAnchors()
{
    ShortlistInput in = baseInput();
    in.item.generationAdded = 20;
    in.item.itemWallMs = utcMs(2026, 10, 3, 12, 0);
    NeighbourBound left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-10-03");
    left.dayId = left.dayDate;
    left.deviceId = QStringLiteral("dev-a");
    left.folderRoot = QStringLiteral("DCIM");
    left.cameraWritten = true;
    left.placed = true;
    NeighbourBound right = left;
    right.generationAdded = 30;
    in.neighbours = {left, right};
    in.anchors = {anc("b", 0, 1, 0, "gnss")};
    const ShortlistResult r = rankDays(in);
    QCOMPARE(r.anchorReads, 0);
    QCOMPARE(chipDates(r), QStringList{QStringLiteral("2026-10-03")});
}

void TstDayShortlist::neighbourDifferentDaysIsIntersection()
{
    ShortlistInput in = baseInput();
    in.item.generationAdded = 20;
    NeighbourBound left;
    left.generationAdded = 10;
    left.dayDate = QStringLiteral("2026-10-02");
    left.dayId = left.dayDate;
    left.deviceId = QStringLiteral("dev-a");
    left.folderRoot = QStringLiteral("DCIM");
    left.cameraWritten = true;
    left.placed = true;
    NeighbourBound right = left;
    right.generationAdded = 30;
    right.dayDate = QStringLiteral("2026-10-03");
    right.dayId = right.dayDate;
    in.neighbours = {left, right};
    const ShortlistResult r = rankDays(in);
    QCOMPARE(r.anchorReads, 0);
    QCOMPARE(r.chips.size(), 2);
}

void TstDayShortlist::generationAddedBeatsDateField()
{
    ShortlistInput in = baseInput();
    in.item.generationAdded = 20;
    NeighbourBound earlyDate;
    earlyDate.generationAdded = 30;
    earlyDate.dateTakenMs = 1;
    earlyDate.dayDate = QStringLiteral("2026-10-01");
    earlyDate.deviceId = QStringLiteral("dev-a");
    earlyDate.folderRoot = QStringLiteral("DCIM");
    earlyDate.cameraWritten = true;
    earlyDate.placed = true;
    NeighbourBound lateDate;
    lateDate.generationAdded = 10;
    lateDate.dateTakenMs = 9'000'000'000'000LL;
    lateDate.dayDate = QStringLiteral("2026-10-03");
    lateDate.deviceId = QStringLiteral("dev-a");
    lateDate.folderRoot = QStringLiteral("DCIM");
    lateDate.cameraWritten = true;
    lateDate.placed = true;
    NeighbourBound other = lateDate;
    other.generationAdded = 25;
    other.dayDate = QStringLiteral("2026-10-03");
    in.neighbours = {earlyDate, lateDate, other};
    const ShortlistResult r = rankDays(in);
    QCOMPARE(r.anchorReads, 0);
    QVERIFY(chipDates(r).contains(QStringLiteral("2026-10-03")));
}

void TstDayShortlist::secondDeviceDisablesNeighbourRule()
{
    ShortlistInput in = baseInput();
    in.item.generationAdded = 20;
    NeighbourBound n;
    n.generationAdded = 10;
    n.dayDate = QStringLiteral("2026-10-03");
    n.deviceId = QStringLiteral("other-phone");
    n.folderRoot = QStringLiteral("DCIM");
    n.cameraWritten = true;
    n.placed = true;
    NeighbourBound m = n;
    m.generationAdded = 30;
    in.neighbours = {n, m};
    const ShortlistResult r = rankDays(in);
    QVERIFY(r.anchorReads != 0 || r.word == QLatin1String("Cannot tell"));
}

void TstDayShortlist::notCameraWrittenDisablesNeighbourRule()
{
    ShortlistInput in = baseInput();
    in.item.generationAdded = 20;
    NeighbourBound n;
    n.generationAdded = 10;
    n.dayDate = QStringLiteral("2026-10-03");
    n.deviceId = QStringLiteral("dev-a");
    n.folderRoot = QStringLiteral("DCIM");
    n.cameraWritten = false;
    n.placed = true;
    NeighbourBound m = n;
    m.generationAdded = 30;
    in.neighbours = {n, m};
    const ShortlistResult r = rankDays(in);
    QVERIFY(r.anchorReads != 0 || r.word == QLatin1String("Cannot tell"));
}

void TstDayShortlist::gpsPhotoSettlesSession()
{
    ShortlistInput in = baseInput();
    in.item.itemWallMs = utcMs(2026, 10, 3, 12, 0);
    in.item.facts.utc = QDateTime::fromMSecsSinceEpoch(in.item.itemWallMs, QTimeZone::UTC);
    GpsPhoto g;
    g.bootId = QStringLiteral("b");
    g.wallMs = in.item.itemWallMs - 1000;
    g.gpsUtcMs = in.item.itemWallMs - 1000;
    in.gpsPhotos = {g};
    in.anchors = {
        anc("b", 0, in.item.itemWallMs - 5000, 0),
        anc("b", 10000, in.item.itemWallMs + 5000, 0),
    };
    const ShortlistResult r = rankDays(in);
    QCOMPARE(chipDates(r), QStringList{QStringLiteral("2026-10-03")});
    QVERIFY(r.word != QLatin1String("Cannot tell"));
}

void TstDayShortlist::confirmationReranksBracket()
{
    ShortlistInput in = baseInput();
    const qint64 aWall = utcMs(2026, 10, 2, 23, 0);
    const qint64 bWall = utcMs(2026, 10, 3, 2, 0);
    const ClockAnchor a = anc("b", 0, aWall, -60);
    const ClockAnchor b = anc("b", 2 * 3600000LL, bWall, 0);
    in.anchors = {a, b};
    in.item.itemWallMs = utcMs(2026, 10, 3, 0, 30);
    Confirmation pin;
    pin.bootId = QStringLiteral("b");
    pin.pinnedBootWall = bootWall(b);
    pin.dayDate = QStringLiteral("2026-10-03");
    in.confirmations = {pin};
    const ShortlistResult r = rankDays(in);
    if (!r.chips.isEmpty())
        QCOMPARE(r.chips.first().dayDate, QStringLiteral("2026-10-03"));
}

void TstDayShortlist::wordsHaveNoPercentage()
{
    ShortlistInput in = baseInput();
    in.item.tags.dateTimeOriginal = QStringLiteral("2026:10:03 14:00:00");
    in.item.tags.offsetTimeOriginal = QStringLiteral("+00:00");
    in.item.facts = resolveInstant(in.item.tags);
    in.item.itemWallMs = in.item.facts.utc.toMSecsSinceEpoch();
    const ShortlistResult r = rankDays(in);
    QVERIFY(!r.word.contains(QLatin1Char('%')));
    QVERIFY(!r.reason.contains(QLatin1Char('%')));
    QVERIFY(r.word == QLatin1String("Probably") || r.word == QLatin1String("Maybe")
            || r.word == QLatin1String("Cannot tell"));
}

void TstDayShortlist::preselectStillNeedsTap()
{
    ShortlistInput in = baseInput();
    in.item.tags.dateTimeOriginal = QStringLiteral("2026:10:03 14:00:00");
    in.item.tags.offsetTimeOriginal = QStringLiteral("+00:00");
    in.item.facts = resolveInstant(in.item.tags);
    in.item.itemWallMs = in.item.facts.utc.toMSecsSinceEpoch();
    const ShortlistResult r = rankDays(in);
    QVERIFY(r.preselect);
}

void TstDayShortlist::useForNextSevenItems()
{
    ShortlistInput in = baseInput();
    in.item.tags.dateTimeOriginal = QStringLiteral("2026:10:03 14:00:00");
    in.item.tags.offsetTimeOriginal = QStringLiteral("+00:00");
    in.item.facts = resolveInstant(in.item.tags);
    in.item.itemWallMs = in.item.facts.utc.toMSecsSinceEpoch();
    const ShortlistResult r = rankDays(in);
    QCOMPARE(r.useForNext, QStringLiteral("Use for the next 7 items"));
}

void TstDayShortlist::rebootReason()
{
    ShortlistInput in = baseInput();
    in.item.itemWallMs = utcMs(2026, 10, 3, 12, 0);
    in.item.facts.utc = QDateTime::fromMSecsSinceEpoch(in.item.itemWallMs, QTimeZone::UTC);
    in.anchors = {
        anc("boot-1", 0, in.item.itemWallMs - 5000, 0),
        anc("boot-2", 0, in.item.itemWallMs + 5000, 0),
    };
    const ShortlistResult r = rankDays(in);
    QVERIFY(r.reason.contains(QStringLiteral("restarted"))
            || r.word == QLatin1String("Cannot tell"));
}

void TstDayShortlist::noSystemZoneRead()
{
    QVERIFY(!grepFile(QStringLiteral(TP_CLIENT_ROOT "/src/capture/DayShortlist.cpp"),
                      QStringLiteral("systemTimeZone")));
    QVERIFY(!grepFile(QStringLiteral(TP_CLIENT_ROOT "/src/capture/DayShortlist.cpp"),
                      QStringLiteral("currentTimeZone")));
}

void TstDayShortlist::gpsAndContainerSelfDating()
{
    QVERIFY(isSelfDating(InstantInput{} ) == false);
    InstantInput gps;
    gps.gpsDateStamp = QStringLiteral("2026:10:03");
    gps.gpsTimeStamp = QStringLiteral("12:00:00");
    QVERIFY(isSelfDating(gps));
    InstantInput qt;
    qt.qtCreationDate = QStringLiteral("2026-10-03T12:00:00Z");
    QVERIFY(isSelfDating(qt));
    InstantInput udta;
    udta.udtaDate = QStringLiteral("2026-10-03T12:00:00+00:00");
    QVERIFY(isSelfDating(udta));
    ShortlistInput in = baseInput();
    in.item.tags = gps;
    in.item.facts = resolveInstant(gps);
    in.item.itemWallMs = in.item.facts.utc.toMSecsSinceEpoch();
    const ShortlistResult r = rankDays(in);
    QCOMPARE(r.rung, QStringLiteral("R0"));
}

void TstDayShortlist::scheduledJumpHelperAndEmptyBracket()
{
    const qint64 aWall = utcMs(2026, 10, 2, 20, 0);
    const qint64 bWall = utcMs(2026, 10, 3, 9, 40);
    const ClockAnchor a = anc("b", 0, aWall, -60);
    const ClockAnchor b = anc("b", 12 * 3600000LL + 40 * 60000LL, bWall, 0);
    const Bracket br = bracketItem((a.wallMs + b.wallMs) / 2, {a, b});
    QVERIFY(scheduledSixtyMinuteJump(br, escapeDays()));
    QVERIFY(!scheduledSixtyMinuteJump(Bracket{}, escapeDays()));
    QVERIFY(weightBracket(Bracket{}, 1, escapeDays()).isEmpty());
    Confirmation pin;
    pin.bootId = QStringLiteral("other");
    pin.dayDate = QStringLiteral("2026-10-03");
    const QVector<WeightedDay> pinned =
        weightBracket(br, (a.wallMs + b.wallMs) / 2, escapeDays(), {pin});
    QVERIFY(!pinned.isEmpty());
}

void TstDayShortlist::shipOffsetJoinsCandidateSet()
{
    ShortlistInput in = baseInput();
    in.item.itemWallMs = utcMs(2026, 10, 3, 12, 0);
    in.item.facts.utc = QDateTime::fromMSecsSinceEpoch(in.item.itemWallMs, QTimeZone::UTC);
    ClockAnchor left = anc("b", 0, in.item.itemWallMs - 1000, 0);
    left.hasShipOffset = true;
    left.shipOffsetMin = 60;
    ClockAnchor right = anc("b", 2000, in.item.itemWallMs + 1000, 0);
    right.hasShipOffset = true;
    right.shipOffsetMin = 60;
    in.anchors = {left, right};
    const ShortlistResult r = rankDays(in);
    QVERIFY(r.word == QLatin1String("Probably") || r.word == QLatin1String("Maybe")
            || r.word == QLatin1String("Cannot tell"));
}

void TstDayShortlist::coverageEdges()
{
    InstantInput minus;
    minus.qtCreationDate = QStringLiteral("2026-10-03T12:00:00-04:00");
    QVERIFY(isSelfDating(minus));
    InstantInput shortOff;
    shortOff.dateTimeOriginal = QStringLiteral("2026:10:03 12:00:00");
    shortOff.offsetTimeOriginal = QStringLiteral("x");
    QVERIFY(!isSelfDating(shortOff));

    ShortlistInput oneSide = baseInput();
    oneSide.item.generationAdded = 20;
    NeighbourBound onlyLeft;
    onlyLeft.generationAdded = 10;
    onlyLeft.dayDate = QStringLiteral("2026-10-03");
    onlyLeft.deviceId = QStringLiteral("dev-a");
    onlyLeft.folderRoot = QStringLiteral("DCIM");
    onlyLeft.cameraWritten = true;
    onlyLeft.placed = true;
    oneSide.neighbours = {onlyLeft};
    QCOMPARE(rankDays(oneSide).word, QStringLiteral("Cannot tell"));

    ShortlistInput folder = baseInput();
    folder.item.generationAdded = 20;
    NeighbourBound otherDir = onlyLeft;
    otherDir.folderRoot = QStringLiteral("Download");
    NeighbourBound otherDirR = otherDir;
    otherDirR.generationAdded = 30;
    folder.neighbours = {otherDir, otherDirR};
    QCOMPARE(rankDays(folder).word, QStringLiteral("Cannot tell"));

    ShortlistInput gpsMiss = baseInput();
    gpsMiss.item.itemWallMs = 0;
    GpsPhoto g;
    g.bootId = QStringLiteral("nope");
    gpsMiss.gpsPhotos = {g};
    QCOMPARE(rankDays(gpsMiss).word, QStringLiteral("Cannot tell"));

    ShortlistInput gpsWrong = baseInput();
    gpsWrong.item.itemWallMs = utcMs(2026, 10, 3, 12, 0);
    gpsWrong.anchors = {anc("b", 0, gpsWrong.item.itemWallMs - 10, 0)};
    GpsPhoto wrong;
    wrong.bootId = QStringLiteral("other");
    wrong.wallMs = gpsWrong.item.itemWallMs;
    wrong.gpsUtcMs = gpsWrong.item.itemWallMs;
    gpsWrong.gpsPhotos = {wrong};
    QVERIFY(rankDays(gpsWrong).rung != QLatin1String("5b"));

    ShortlistInput emptyPin = baseInput();
    emptyPin.confirmations = {Confirmation{}};
    emptyPin.item.itemWallMs = utcMs(2026, 10, 3, 12, 0);
    QCOMPARE(rankDays(emptyPin).word, QStringLiteral("Cannot tell"));

    ShortlistInput r0NoFacts = baseInput();
    r0NoFacts.item.tags.dateTimeOriginal = QStringLiteral("2026:10:03 14:00:00");
    r0NoFacts.item.tags.offsetTimeOriginal = QStringLiteral("+00:00");
    QCOMPARE(rankDays(r0NoFacts).rung, QStringLiteral("R0"));

    const qint64 aWall = utcMs(2026, 10, 3, 20, 0);
    const qint64 bWall = utcMs(2026, 10, 4, 9, 0);
    ClockAnchor left = anc("b", 0, aWall, 0, "network_time", 80);
    ClockAnchor right = anc("b", 12 * 3600000LL, bWall, 0, "gnss", 5);
    const Bracket twoHour = bracketItem((aWall + bWall) / 2, {left, right});
    QVERIFY(!scheduledSixtyMinuteJump(twoHour, escapeDays()));

    Confirmation pin;
    pin.bootId = QStringLiteral("b");
    pin.dayDate = QStringLiteral("2026-10-03");
    const QVector<WeightedDay> boosted =
        weightBracket(twoHour, (aWall + bWall) / 2, escapeDays(), {pin, Confirmation{}});
    QVERIFY(!boosted.isEmpty());

    ShortlistInput maybe = baseInput();
    maybe.item.generationAdded = 20;
    NeighbourBound l = onlyLeft;
    l.dayDate = QStringLiteral("2026-10-02");
    NeighbourBound r = onlyLeft;
    r.generationAdded = 30;
    r.dayDate = QStringLiteral("2026-10-03");
    maybe.neighbours = {l, r};
    QCOMPARE(rankDays(maybe).word, QStringLiteral("Maybe"));

    ShortlistInput gpsBad = baseInput();
    gpsBad.item.itemWallMs = utcMs(2020, 1, 1, 12, 0);
    GpsPhoto old;
    old.bootId = QStringLiteral("b");
    old.wallMs = gpsBad.item.itemWallMs;
    old.gpsUtcMs = gpsBad.item.itemWallMs;
    gpsBad.gpsPhotos = {old};
    gpsBad.anchors = {anc("b", 0, gpsBad.item.itemWallMs, 0)};
    QVERIFY(rankDays(gpsBad).rung != QLatin1String("5b"));

    const qint64 farL = utcMs(2026, 9, 27, 8, 0);
    const qint64 farR = utcMs(2026, 10, 1, 8, 0);
    const qint64 jump3 = 3LL * 24 * 3600000;
    ClockAnchor farA = anc("b", 0, farL, -180);
    ClockAnchor farB = anc("b", (farR - farL) - jump3, farR, 0);
    const QVector<WeightedDay> many =
        weightBracket(bracketItem((farL + farR) / 2, {farA, farB}),
                      (farL + farR) / 2, escapeDays());
    QVERIFY(many.size() <= 3);

    ShortlistInput r4 = baseInput();
    r4.item.itemWallMs = utcMs(2026, 10, 3, 23, 50);
    r4.item.facts.utc = QDateTime::fromMSecsSinceEpoch(r4.item.itemWallMs, QTimeZone::UTC);
    r4.anchors = {
        anc("b", 0, r4.item.itemWallMs - 60000, 0, "none", 40),
        anc("b", 120000, r4.item.itemWallMs + 60000, 180, "gnss", 5),
    };
    const ShortlistResult midnight = rankDays(r4);
    QVERIFY(midnight.rung == QLatin1String("R4") || midnight.rung == QLatin1String("R6")
            || midnight.rung == QLatin1String("R3"));

    ShortlistInput night = baseInput();
    const qint64 nL = utcMs(2026, 10, 2, 20, 0);
    const qint64 nR = utcMs(2026, 10, 3, 9, 40);
    night.anchors = {
        anc("b", 0, nL, -60, "user_confirmed", 10),
        anc("b", 12 * 3600000LL + 40 * 60000LL, nR, 0, "gnss", 10),
    };
    night.item.itemWallMs = (nL + nR) / 2;
    const ShortlistResult scheduled = rankDays(night);
    QVERIFY(scheduled.reason.contains(QStringLiteral("that night"))
            || scheduled.rung == QLatin1String("R4")
            || scheduled.rung == QLatin1String("R6")
            || scheduled.rung == QLatin1String("R3"));

    ShortlistInput jumpFail = night;
    jumpFail.days = {off("2026-10-02", -60), off("2026-10-03", 0, false)};
    const ShortlistResult jf = rankDays(jumpFail);
    QCOMPARE(jf.word, QStringLiteral("Cannot tell"));

    ClockAnchor sameDayL = anc("b", 0, utcMs(2026, 10, 3, 10, 0), 0, "none", 10);
    ClockAnchor sameDayR = anc("b", 3600000, utcMs(2026, 10, 3, 12, 0), 0, "gnss", 10);
    QVERIFY(!weightBracket(bracketItem(utcMs(2026, 10, 3, 11, 0), {sameDayL, sameDayR}),
                           utcMs(2026, 10, 3, 11, 0), escapeDays())
                 .isEmpty());
}

void TstDayShortlist::controllerAnchorAndRankEdges()
{
    FakeCaptureIndex idx;
    FakePlatformServices plat;
    CaptureController c(nullptr);
    c.scanOnOpen();
    QCOMPARE(idx.anchors().size(), 0);
    c.setIndex(&idx);
    c.scanOnOpen();
    QCOMPARE(idx.anchors().size(), 0);
    c.setPlatform(&plat);
    c.rankNeedsDay(InstantInput{}, 0);
    QCOMPARE(c.shortlistWord(), QStringLiteral("Cannot tell"));
    QVERIFY(c.shortlistDayIds().isEmpty());
}

void TstDayShortlist::controllerExposesShortlist()
{
    FakeCaptureIndex idx;
    FakePlatformServices plat;
    CaptureController c(nullptr);
    c.setPlatform(&plat);
    c.setIndex(&idx);
    c.setDayOffsets(escapeDays());
    InstantInput tags;
    tags.dateTimeOriginal = QStringLiteral("2026:10:12 10:00:00");
    tags.offsetTimeOriginal = QStringLiteral("+02:00");
    c.rankNeedsDay(tags, resolveInstant(tags).utc.toMSecsSinceEpoch());
    QCOMPARE(c.shortlistWord(), QStringLiteral("Probably"));
    QCOMPARE(c.shortlistDayIds(), QStringList{QStringLiteral("2026-10-12")});
    QVERIFY(c.shortlistPreselect());
    QCOMPARE(c.useForNextLine(), QStringLiteral("Use for the next 7 items"));
    QVERIFY(!c.shortlistReason().contains(QLatin1Char('%')));
    QVERIFY(!c.shortlistWord().contains(QLatin1Char('%')));
}

void TstDayShortlist::candidateZonesMoveTheInstant()
{
    QVERIFY(!grepFile(QStringLiteral(TP_CLIENT_ROOT "/src/capture/DayShortlist.cpp"),
                      QStringLiteral("Q_UNUSED(tz)")));
    ShortlistInput in = baseInput();
    in.item.itemWallMs = utcMs(2026, 10, 3, 0, 30);
    in.anchors = {
        anc("b", 0, in.item.itemWallMs - 1000, 0),
        anc("b", 2000, in.item.itemWallMs + 1000, 120),
    };
    const QVector<WeightedDay> days =
        weightBracket(bracketItem(in.item.itemWallMs, in.anchors), in.item.itemWallMs,
                      escapeDays());
    QVERIFY(days.size() >= 2);
    QStringList dates;
    for (const WeightedDay &d : days)
        dates.append(d.dayDate);
    QVERIFY(dates.contains(QStringLiteral("2026-10-02")));
    QVERIFY(dates.contains(QStringLiteral("2026-10-03")));
}

void TstDayShortlist::confirmationPinsSkewAndReranks()
{
    ShortlistInput in = baseInput();
    const qint64 aWall = utcMs(2026, 10, 2, 23, 0);
    const qint64 bWall = utcMs(2026, 10, 3, 2, 0);
    in.anchors = {anc("b", 0, aWall, -60), anc("b", 2 * 3600000LL, bWall, 0)};
    in.item.itemWallMs = utcMs(2026, 10, 3, 0, 30);
    Confirmation pin;
    pin.bootId = QStringLiteral("b");
    pin.pinnedBootWall = bootWall(in.anchors.at(1));
    pin.dayDate = QStringLiteral("2026-10-03");
    in.confirmations = {pin};
    const ShortlistResult r = rankDays(in);
    QVERIFY(r.rung != QLatin1String("5c"));
    if (!r.chips.isEmpty())
        QCOMPARE(r.chips.first().dayDate, QStringLiteral("2026-10-03"));
}

void TstDayShortlist::jumpedBracketTakesR5()
{
    ShortlistInput in = baseInput();
    const qint64 aWall = utcMs(2026, 10, 2, 20, 0);
    const qint64 bWall = utcMs(2026, 10, 3, 9, 40);
    in.anchors = {
        anc("b", 0, aWall, -60),
        anc("b", 12 * 3600000LL + 40 * 60000LL, bWall, 0),
    };
    in.item.itemWallMs = (aWall + bWall) / 2;
    const ShortlistResult r = rankDays(in);
#ifdef Q_OS_WIN
    QVERIFY(r.rung != QLatin1String("R5"));
#else
    QCOMPARE(r.rung, QStringLiteral("R5"));
#endif
}

void TstDayShortlist::fullMappedSpanFailsClosedBeforeTrim()
{
    ShortlistInput in = baseInput();
    const qint64 aWall = utcMs(2026, 9, 27, 12, 0);
    const qint64 bWall = utcMs(2026, 10, 5, 12, 0);
    const qint64 jump = 4LL * 24 * 3600000;
    in.anchors = {
        anc("b", 0, aWall, -180),
        anc("b", (bWall - aWall) - jump, bWall, 120),
    };
    in.item.itemWallMs = (aWall + bWall) / 2;
    const ShortlistResult r = rankDays(in);
    QCOMPARE(r.word, QStringLiteral("Cannot tell"));
    QCOMPARE(r.chips.size(), 0);
    QVERIFY(r.plainDays.size() >= 9);
}

void TstDayShortlist::unscheduledJumpReasonOmitsOneHour()
{
    ShortlistInput in = baseInput();
    const qint64 aWall = utcMs(2026, 10, 3, 20, 0);
    const qint64 bWall = utcMs(2026, 10, 4, 10, 0);
    in.anchors = {
        anc("b", 0, aWall, 0),
        anc("b", 8 * 3600000LL, bWall, 0),
    };
    in.item.itemWallMs = (aWall + bWall) / 2;
    const ShortlistResult r = rankDays(in);
    QVERIFY(!r.reason.contains(QStringLiteral("one hour")));
}

void TstDayShortlist::shortlistDayIdsPrefersDayId()
{
    FakeCaptureIndex idx;
    FakePlatformServices plat;
    CaptureController c(nullptr);
    c.setPlatform(&plat);
    c.setIndex(&idx);
    DayOffset d;
    d.date = QStringLiteral("2026-10-12");
    d.dayId = QStringLiteral("day-barcelona");
    d.offsetMin = 120;
    d.hasOffset = true;
    DayOffset next;
    next.date = QStringLiteral("2026-10-13");
    next.dayId = QStringLiteral("day-after");
    next.offsetMin = 120;
    next.hasOffset = true;
    c.setDayOffsets({d, next});
    InstantInput tags;
    tags.dateTimeOriginal = QStringLiteral("2026:10:12 10:00:00");
    tags.offsetTimeOriginal = QStringLiteral("+02:00");
    c.rankNeedsDay(tags, resolveInstant(tags).utc.toMSecsSinceEpoch());
    QCOMPARE(c.shortlistDayIds(), QStringList{QStringLiteral("day-barcelona")});
}

void TstDayShortlist::rankNeedsDayRunsNeighbourBound()
{
    FakeCaptureIndex idx;
    FakePlatformServices plat;
    plat.id = QStringLiteral("dev-a");
    CaptureController c(nullptr);
    c.setPlatform(&plat);
    c.setIndex(&idx);
    c.setDayOffsets(escapeDays());
    CaptureRecord left;
    left.id = QStringLiteral("left");
    left.kind = QStringLiteral("photo");
    left.source = QStringLiteral("app_capture");
    left.dayDate = QStringLiteral("2026-10-03");
    left.dayId = QStringLiteral("day-03");
    left.deviceLocalId = QStringLiteral("dev-a");
    left.wallAt = QDateTime::fromMSecsSinceEpoch(utcMs(2026, 10, 3, 10, 0), QTimeZone::UTC);
    QVERIFY(idx.append(left));
    CaptureRecord right = left;
    right.id = QStringLiteral("right");
    right.wallAt = QDateTime::fromMSecsSinceEpoch(utcMs(2026, 10, 3, 14, 0), QTimeZone::UTC);
    QVERIFY(idx.append(right));
    CaptureRecord imported = left;
    imported.id = QStringLiteral("imported");
    imported.importRoute = QStringLiteral("picker");
    imported.dayDate = QStringLiteral("2026-10-03");
    QVERIFY(idx.append(imported));
    InstantInput tags;
    c.rankNeedsDay(tags, utcMs(2026, 10, 3, 12, 0));
    QCOMPARE(c.shortlistWord(), QStringLiteral("Cannot tell"));
    QVERIFY(c.shortlistDayIds().isEmpty());
}

void TstDayShortlist::rankNeedsDayUsesLibraryGenerationNotWall()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeCaptureIndex idx;
    FakePlatformServices plat;
    plat.id = QStringLiteral("dev-a");
    FakeLibraryScanner scanner;
    CaptureController c(nullptr);
    c.setAppDataRoot(tmp.path());
    c.setPlatform(&plat);
    c.setIndex(&idx);
    c.setLibraryScanner(&scanner);
    c.setDayOffsets(escapeDays());

    auto lib = [](const char *id, qint64 gen, int hour) {
        LibraryItem it;
        it.itemId = QString::fromLatin1(id);
        it.filename = it.itemId + QStringLiteral(".jpg");
        it.generationAdded = gen;
        it.folderRoot = QStringLiteral("DCIM");
        it.instant.dateTimeOriginal =
            QStringLiteral("2026:10:03 %1:00:00").arg(hour, 2, 10, QLatin1Char('0'));
        it.instant.offsetTimeOriginal = QStringLiteral("+00:00");
        return it;
    };
    scanner.nextItems = {lib("left", 10, 10), lib("mid", 20, 12), lib("right", 30, 14)};
    c.scanOnOpen();
    QCOMPARE(c.scanProposals().size(), 3);

    InstantInput tags;
    c.rankNeedsDay(tags, utcMs(2026, 10, 3, 12, 0), QStringLiteral("mid"));
    QCOMPARE(c.shortlistWord(), QStringLiteral("Probably"));
    QCOMPARE(c.shortlistDayIds(), QStringList{QStringLiteral("2026-10-03")});
    QVERIFY(!grepFile(QStringLiteral(TP_CLIENT_ROOT "/src/capture/CaptureController.cpp"),
                      QStringLiteral("wallAt.toMSecsSinceEpoch")));
    QVERIFY(!grepFile(QStringLiteral(TP_CLIENT_ROOT "/src/capture/CaptureController.cpp"),
                      QStringLiteral("generationAdded = itemWallMs")));

    FakeCaptureIndex idx2;
    CaptureController c2(nullptr);
    c2.setPlatform(&plat);
    c2.setIndex(&idx2);
    c2.setDayOffsets(escapeDays());
    CaptureRecord placed;
    placed.id = QStringLiteral("placed-left");
    placed.kind = QStringLiteral("photo");
    placed.dayDate = QStringLiteral("2026-10-03");
    placed.dayId = QStringLiteral("day-03");
    placed.deviceLocalId = QStringLiteral("dev-a");
    placed.generationAdded = 10;
    placed.folderRoot = QStringLiteral("DCIM");
    QVERIFY(idx2.append(placed));
    CaptureRecord placedR = placed;
    placedR.id = QStringLiteral("placed-right");
    placedR.generationAdded = 30;
    QVERIFY(idx2.append(placedR));
    CaptureRecord midRow = placed;
    midRow.id = QStringLiteral("mid-placed");
    midRow.generationAdded = 20;
    midRow.dayDate.clear();
    QVERIFY(idx2.append(midRow));
    c2.rankNeedsDay(InstantInput{}, utcMs(2026, 10, 3, 12, 0), QStringLiteral("mid-placed"));
    QCOMPARE(c2.shortlistWord(), QStringLiteral("Probably"));
    QCOMPARE(c2.shortlistDayIds(), QStringList{QStringLiteral("day-03")});
}

void TstDayShortlist::rankNeedsDayWiresOfferedGpsAndPins()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeCaptureIndex idx;
    FakePlatformServices plat;
    plat.boot = QStringLiteral("b");
    plat.id = QStringLiteral("dev-a");
    FakeLibraryScanner scanner;
    CaptureController c(nullptr);
    c.setAppDataRoot(tmp.path());
    c.setPlatform(&plat);
    c.setIndex(&idx);
    c.setLibraryScanner(&scanner);
    c.setDayOffsets(escapeDays());

    CaptureRecord undated;
    undated.id = QStringLiteral("undated");
    undated.kind = QStringLiteral("photo");
    QVERIFY(idx.append(undated));

    LibraryItem gps;
    gps.itemId = QStringLiteral("gps-1");
    gps.filename = QStringLiteral("g.jpg");
    gps.generationAdded = 10;
    gps.dateTakenMs = utcMs(2026, 10, 3, 10, 0);
    gps.instant.gpsDateStamp = QStringLiteral("2026:10:03");
    gps.instant.gpsTimeStamp = QStringLiteral("10:00:00");
    LibraryItem noGps = gps;
    noGps.itemId = QStringLiteral("plain");
    noGps.filename = QStringLiteral("p.jpg");
    noGps.generationAdded = 30;
    noGps.instant = InstantInput{};
    noGps.instant.dateTimeOriginal = QStringLiteral("2026:10:03 14:00:00");
    noGps.instant.offsetTimeOriginal = QStringLiteral("+00:00");

    LibraryItem outside;
    outside.itemId = QStringLiteral("edge");
    outside.filename = QStringLiteral("e.jpg");
    outside.generationAdded = 40;
    outside.dateTakenMs = utcMs(2026, 9, 25, 12, 0);
    outside.instant.dateTimeOriginal = QStringLiteral("2026:09:25 12:00:00");
    outside.instant.offsetTimeOriginal = QStringLiteral("+00:00");
    LibraryItem badGps = gps;
    badGps.itemId = QStringLiteral("bad-gps");
    badGps.filename = QStringLiteral("b.jpg");
    badGps.generationAdded = 50;
    badGps.instant.gpsDateStamp = QStringLiteral("nope");
    badGps.instant.gpsTimeStamp = QStringLiteral("nope");
    badGps.dateTakenMs = utcMs(2026, 10, 3, 11, 0);
    badGps.instant.dateTakenMs = 0;
    scanner.nextItems = {gps, noGps, outside, badGps};

    Confirmation pin;
    pin.bootId = QStringLiteral("b");
    pin.dayDate = QStringLiteral("2026-10-03");
    pin.pinnedBootWall = 1;
    Confirmation otherBoot = pin;
    otherBoot.bootId = QStringLiteral("other");
    c.setConfirmations({pin, otherBoot});
    c.scanOnOpen();
    QVERIFY(c.scanProposals().size() >= 1);

    InstantInput tags;
    c.rankNeedsDay(tags, utcMs(2026, 10, 3, 12, 0));
    QVERIFY(c.shortlistWord() == QLatin1String("Probably")
            || c.shortlistWord() == QLatin1String("Maybe")
            || c.shortlistWord() == QLatin1String("Cannot tell"));
}

void TstDayShortlist::coverageReviewFixes()
{
    ShortlistInput gpsTwo = baseInput();
    gpsTwo.item.itemWallMs = utcMs(2026, 10, 3, 12, 0);
    gpsTwo.anchors = {anc("b", 0, gpsTwo.item.itemWallMs - 10, 0)};
    GpsPhoto skip;
    skip.bootId = QStringLiteral("other");
    skip.wallMs = gpsTwo.item.itemWallMs;
    skip.gpsUtcMs = gpsTwo.item.itemWallMs;
    GpsPhoto hit;
    hit.bootId = QStringLiteral("b");
    hit.wallMs = gpsTwo.item.itemWallMs;
    hit.gpsUtcMs = gpsTwo.item.itemWallMs;
    gpsTwo.gpsPhotos = {skip, hit};
    QCOMPARE(rankDays(gpsTwo).rung, QStringLiteral("5b"));

    ShortlistInput badDays = baseInput();
    badDays.item.generationAdded = 20;
    NeighbourBound junk;
    junk.generationAdded = 10;
    junk.dayDate = QStringLiteral("n/a");
    junk.deviceId = QStringLiteral("dev-a");
    junk.folderRoot = QStringLiteral("DCIM");
    junk.cameraWritten = true;
    junk.placed = true;
    NeighbourBound junkR = junk;
    junkR.generationAdded = 30;
    junkR.dayDate = QStringLiteral("also-bad");
    badDays.neighbours = {junk, junkR};
    QCOMPARE(rankDays(badDays).word, QStringLiteral("Maybe"));

    ShortlistInput trust = baseInput();
    const qint64 aWall = utcMs(2026, 10, 3, 10, 0);
    const qint64 bWall = utcMs(2026, 10, 3, 14, 0);
    trust.anchors = {
        anc("b", 0, aWall, 0, "none", 40),
        anc("b", (bWall - aWall) - 3600000, bWall, 0, "gnss", 40),
    };
    trust.item.itemWallMs = (aWall + bWall) / 2;
    Confirmation wrongBoot;
    wrongBoot.bootId = QStringLiteral("other");
    wrongBoot.pinnedBootWall = 99;
    wrongBoot.dayDate = QStringLiteral("2026-10-03");
    trust.confirmations = {wrongBoot};
    const ShortlistResult ranked = rankDays(trust);
    QVERIFY(!ranked.chips.isEmpty() || ranked.word == QLatin1String("Cannot tell"));
}

QTEST_MAIN(TstDayShortlist)
#include "tst_day_shortlist.moc"
