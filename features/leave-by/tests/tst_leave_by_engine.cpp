// Brief 13 K5, K6, K9, K10, K11, K15, K16, K17, K22, K28. The leave-by engine is
// the one place the subtraction is spelled, and it is pure: no QObject, no Qt UI
// type, no network, no file, no wall clock of its own - both clocks arrive as
// arguments, which is the whole injection seam.
//
// What this seam has to prove:
//   K9   the arithmetic, term by term, including the terms that must NOT appear:
//        gangway_open is read on the day row and never subtracted, and
//        tender_out_min is product 6.1's outbound leg, not a leave-by term.
//   K11  a pack miss paints no time at all. A leave-by built out of the buffer
//        alone would look authoritative and be wrong.
//   C1   the numeral survives an unknown ship clock; the slack does not. K6's
//        own definition of hasLeaveBy carries no offset term.
//   K10  when the slack is not live the ladder is ok, the line is empty, and the
//        numeral is still painted - a stale slack must never look live.
//   K22  the h12 wrap and the hand parse stay in TimeDomain. This file's
//        structural cases are the engine's share of Guard A and Guard B.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QDateTime>
#include <QFile>
#include <QString>
#include <QStringList>
#include <QTime>
#include <QTimeZone>
#include <QVector>

#include <climits>
#include <optional>

#include "LeaveByEngine.h"
#include "TimeDomain.h"

namespace {

/// The arithmetic fixture every case below varies one term of: all aboard
/// 16:30 (990), walk 18 / taxi 8, contingency 0 walking and 5 by taxi,
/// buffer 15.
///
/// These minutes are SYNTHETIC. They are not the shipped pack's - the pipeline
/// measured Halifax at a 17-minute walk, and that number, with the 958 /
/// "3:58" it produces, is pinned in tst_leave_by_walk_pack.cpp against the
/// shipped bytes. The engine is pure: both clocks and every minute arrive as
/// arguments, so binding this file to a manifest would mean a re-export
/// reprinting an arithmetic suite. Its job is that the subtraction is right for
/// whatever it is handed, and 18 is what it is handed here.
LeaveByInputs halifax()
{
    LeaveByInputs in;
    in.dayKind = QStringLiteral("port");
    in.date = QDate(2026, 9, 28);
    in.segmentTimeOffsetMin = -180;
    in.allAboardMin = 990;
    in.packHit = true;
    in.walkMin = 18;
    in.taxiMin = 8;
    in.contingencyWalkMin = 0;
    in.contingencyTaxiMin = 5;
    in.bufferMin = 15;
    in.mode = QStringLiteral("walk");
    return in;
}

/// A UTC instant that is `minutes` past ship midnight on the Halifax day, given
/// the -180 offset. Built by going the other way through the same offset, so the
/// test states the ship clock it means rather than an arithmetic result.
QDateTime shipClockAt(int minutes, int offsetMin = -180, QDate date = QDate(2026, 9, 28))
{
    const QDateTime ship(date, QTime(minutes / 60, minutes - (minutes / 60) * 60),
                         QTimeZone::UTC);
    return ship.addSecs(-static_cast<qint64>(offsetMin) * 60);
}

QString readSource(const QString &relative)
{
    QFile source(QStringLiteral(TP_REPO_ROOT) + QLatin1Char('/') + relative);
    if (!source.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(source.readAll());
}

/// The same source with every `//` comment removed, so a doc comment that names
/// a banned shape does not read as the shape. Copied deliberately from
/// tst_ashore_window.cpp: the guards are per-file, and a shared helper would
/// have to live in a header both binaries link, which is more machinery than
/// two eight-line functions are worth.
QString withoutComments(const QString &source)
{
    QStringList kept;
    const QStringList lines = source.split(QLatin1Char('\n'));
    kept.reserve(lines.size());
    for (const QString &line : lines) {
        const int slashes = line.indexOf(QStringLiteral("//"));
        kept.append(slashes < 0 ? line : line.left(slashes));
    }
    return kept.join(QLatin1Char('\n'));
}

QString rowText(const LeaveBySnapshot &snapshot, const char *label)
{
    for (const SubtractionRow &row : snapshot.rows) {
        if (row.label == QString::fromLatin1(label))
            return row.text;
    }
    return QString();
}

QStringList rowLabels(const LeaveBySnapshot &snapshot)
{
    QStringList labels;
    for (const SubtractionRow &row : snapshot.rows)
        labels.append(row.label);
    return labels;
}

} // namespace

class TstLeaveByEngine : public QObject
{
    Q_OBJECT

private slots:
    // Seam B - the arithmetic
    void theSubtractionIsTermByTerm();
    void taxiModeTakesTheTaxiMinutesAndItsContingency();
    void tenderSubtractsOnlyWhenTheDayIsTender();
    void theGangwayQueueSubtracts();
    void aSeaDayHasNoLeaveBy();
    void everyNonPortKindHasNoLeaveBy();
    void anAbsentAllAboardNamesItself();
    void aPackMissPaintsNoTimeAtAll();
    void travelBeyondAllAboardIsNotEnoughTimeAshore();
    void theTwoEndsOfTheShipDay();

    // Seam C - the clock
    void theSlackIsLiveOnTheShipsOwnDay();
    void anotherShipDayBlocksTheSlackAndKeepsTheNumeral();
    void anAbsentOffsetBlocksTheClockAndKeepsTheNumeral();
    void anAbsentOffsetOnASeaDayStillNamesTheUnknownClock();
    void theUtcDateIsNeverTheShipDate();
    void shipMidnightIsLiveAndTheMinuteBeforeIsNot();
    void anInvalidInstantIsNoClock();

    // Seam D - the ladder
    void ladderOfTheThreeBands();
    void ladderOfTheTwoBoundaries();
    void ladderOfTheExtremes();
    void theSlackLineFollowsTheLadder();
    void theTaxiActionNeedsALiveAlert();

    // Seam E - journeyProgress
    void journeyProgressIsTheFractionOfTheShoreDay();
    void journeyProgressIsZeroWithoutALiveClockOrAnArrival();
    void journeyProgressClampsBothEnds();

    // Seam F - texts and rows
    void travelMetaNamesTheModeAndTheBuffer();
    void locationMetaNamesBothModes();
    void locationTitleAndPositionLabelAreFixed();
    void theDeviceClockIsItsOwnLine();
    void rowsAreInOrderAndOmitTheZeroes();
    void rowsAreEmptyWithoutALeaveBy();
    void theRowMinutesAlwaysSumToTheSubtraction();
    void theInputsHashIsStableAndFieldSensitive();

    // Seam G - purity and versioning, structural
    void theEngineHeaderIsNotAQtObject();
    void theEngineCallsTimeDomainAndKeepsNoClockBody();
    void theEngineSourcesStayAscii();
    void theInputsCarryNoGangwayOpenAndNoTenderOut();
    void theEngineVersionLivesBesideTheRules();
};

void TstLeaveByEngine::theSubtractionIsTermByTerm()
{
    // 990 - (18 walk + 15 buffer + 0 contingency) = 957 -> "3:57", over the
    // synthetic minutes halifax() hands it. K22 forbids tuning a number to
    // reprint a mockup; what it pins for the SHIPPED walk is 17 -> 958 ->
    // "3:58", and that lives in tst_leave_by_walk_pack.cpp, where the bytes
    // are read.
    const LeaveBySnapshot out = computeLeaveBy(halifax(), shipClockAt(600), QDateTime());
    QVERIFY(out.hasLeaveBy);
    QVERIFY(out.unavailableReason.isEmpty());
    QCOMPARE(out.leaveByMin, 957);
    QCOMPARE(out.leaveByText, QStringLiteral("3:57"));
    QCOMPARE(out.allAboardText, QStringLiteral("4:30"));
}

void TstLeaveByEngine::taxiModeTakesTheTaxiMinutesAndItsContingency()
{
    LeaveByInputs in = halifax();
    in.mode = QStringLiteral("taxi");
    // 990 - (8 taxi + 5 taxi contingency + 15 buffer) = 962, and 962 minutes
    // past ship midnight is 16:02, which the twelve-hour table paints "4:02".
    // The plan's own worked line says "3:02"; 990 is pinned at "4:30" three
    // tests up, so 28 minutes earlier cannot be an hour earlier as well.
    const LeaveBySnapshot out = computeLeaveBy(in, shipClockAt(600), QDateTime());
    QCOMPARE(out.leaveByMin, 962);
    QCOMPARE(out.leaveByText, QStringLiteral("4:02"));
}

void TstLeaveByEngine::tenderSubtractsOnlyWhenTheDayIsTender()
{
    // K28. The return leg counts on a tender day and does not exist on a
    // gangway day, and the same 20 minutes must not leak across that line.
    LeaveByInputs on = halifax();
    on.tender = true;
    on.tenderBackMin = 20;
    QCOMPARE(computeLeaveBy(on, shipClockAt(600), QDateTime()).leaveByMin, 937);

    LeaveByInputs off = on;
    off.tender = false;
    QCOMPARE(computeLeaveBy(off, shipClockAt(600), QDateTime()).leaveByMin, 957);
}

void TstLeaveByEngine::theGangwayQueueSubtracts()
{
    LeaveByInputs in = halifax();
    in.gangwayQueueMin = 10;
    QCOMPARE(computeLeaveBy(in, shipClockAt(600), QDateTime()).leaveByMin, 947);
}

void TstLeaveByEngine::aSeaDayHasNoLeaveBy()
{
    LeaveByInputs in = halifax();
    in.dayKind = QStringLiteral("sea");
    const LeaveBySnapshot out = computeLeaveBy(in, shipClockAt(600), QDateTime());
    QVERIFY(!out.hasLeaveBy);
    // Not a failure, so it names nothing: a sea day is simply not a leave-by day.
    QVERIFY(out.unavailableReason.isEmpty());
    QVERIFY(out.leaveByText.isEmpty());
    QCOMPARE(out.leaveByMin, 0);
}

void TstLeaveByEngine::everyNonPortKindHasNoLeaveBy()
{
    // Q5. Only a port day has a shore to come back from.
    for (const char *kind : {"sea", "embark", "disembark", "drive", "rest", ""}) {
        LeaveByInputs in = halifax();
        in.dayKind = QString::fromLatin1(kind);
        const LeaveBySnapshot out = computeLeaveBy(in, shipClockAt(600), QDateTime());
        QVERIFY2(!out.hasLeaveBy, kind);
        QVERIFY2(out.unavailableReason.isEmpty(), kind);
        QVERIFY2(out.rows.isEmpty(), kind);
    }
}

void TstLeaveByEngine::anAbsentAllAboardNamesItself()
{
    // The live path before migration 013 reaches :8091: the day row arrives with
    // no all-aboard, and the page says so rather than painting a guess.
    LeaveByInputs in = halifax();
    in.allAboardMin.reset();
    const LeaveBySnapshot out = computeLeaveBy(in, shipClockAt(600), QDateTime());
    QVERIFY(!out.hasLeaveBy);
    QCOMPARE(out.unavailableReason, QStringLiteral("all aboard time unknown"));
    QVERIFY(out.leaveByText.isEmpty());
    QVERIFY(out.allAboardText.isEmpty());
}

void TstLeaveByEngine::aPackMissPaintsNoTimeAtAll()
{
    // K11. Without curated minutes there is no walk to subtract, and a time
    // built out of the buffer alone would read as authoritative.
    LeaveByInputs in = halifax();
    in.packHit = false;
    in.walkMin = 0;
    in.taxiMin = 0;
    const LeaveBySnapshot out = computeLeaveBy(in, shipClockAt(600), QDateTime());
    QVERIFY(!out.hasLeaveBy);
    QCOMPARE(out.unavailableReason, QStringLiteral("walk time unknown"));
    QVERIFY(out.leaveByText.isEmpty());
    QCOMPARE(out.leaveByMin, 0);
    QVERIFY(out.travelMeta.isEmpty());
    QVERIFY(out.locationMeta.isEmpty());
}

void TstLeaveByEngine::travelBeyondAllAboardIsNotEnoughTimeAshore()
{
    // Boundary. A curated walk longer than the shore day is a real pack error,
    // and a negative numeral would format to nothing while still reading as a
    // valid leave-by everywhere else.
    LeaveByInputs in = halifax();
    in.allAboardMin = 30;
    in.walkMin = 100;
    const LeaveBySnapshot out = computeLeaveBy(in, shipClockAt(600), QDateTime());
    QVERIFY(!out.hasLeaveBy);
    QCOMPARE(out.unavailableReason, QStringLiteral("not enough time ashore"));
    QVERIFY(out.leaveByText.isEmpty());
    QCOMPARE(out.leaveByMin, 0);
    QVERIFY(out.rows.isEmpty());
    // The day's own all-aboard is still a fact, and the chrome may name it.
    QCOMPARE(out.allAboardText, QStringLiteral("12:30"));
}

void TstLeaveByEngine::theTwoEndsOfTheShipDay()
{
    // Both boundaries of formatShip12's range, reached through the subtraction
    // rather than by calling the formatter directly.
    LeaveByInputs midnight = halifax();
    midnight.allAboardMin = 0;
    midnight.walkMin = 0;
    midnight.bufferMin = 0;
    const LeaveBySnapshot first = computeLeaveBy(midnight, shipClockAt(600), QDateTime());
    QVERIFY(first.hasLeaveBy);
    QCOMPARE(first.leaveByMin, 0);
    QCOMPARE(first.leaveByText, QStringLiteral("12:00"));

    LeaveByInputs last = midnight;
    last.allAboardMin = 1439;
    const LeaveBySnapshot end = computeLeaveBy(last, shipClockAt(600), QDateTime());
    QCOMPARE(end.leaveByMin, 1439);
    QCOMPARE(end.leaveByText, QStringLiteral("11:59"));
}

void TstLeaveByEngine::theSlackIsLiveOnTheShipsOwnDay()
{
    // 14:47 ship time on the day itself: 957 - 887 = 70 minutes of slack.
    const LeaveBySnapshot out = computeLeaveBy(halifax(), shipClockAt(887), QDateTime());
    QVERIFY(out.slackLive);
    QCOMPARE(out.slackMin, 70);
    QCOMPARE(out.ladder, QStringLiteral("ok"));
    QCOMPARE(out.clockLine, QStringLiteral("2:47 ship time"));
}

void TstLeaveByEngine::anotherShipDayBlocksTheSlackAndKeepsTheNumeral()
{
    // K10. A day the user paged to, or an August desktop: the numeral is still
    // the truth about that day, and the slack is not live, so it reads ok and
    // says nothing.
    const LeaveBySnapshot out =
        computeLeaveBy(halifax(), shipClockAt(887, -180, QDate(2026, 9, 30)), QDateTime());
    QVERIFY(out.hasLeaveBy);
    QCOMPARE(out.leaveByText, QStringLiteral("3:57"));
    QVERIFY(!out.slackLive);
    QCOMPARE(out.slackMin, 0);
    QCOMPARE(out.ladder, QStringLiteral("ok"));
    QVERIFY(out.slackLine.isEmpty());
    // The clock itself is still known - it is simply not this day's clock.
    QCOMPARE(out.clockLine, QStringLiteral("2:47 ship time"));
}

void TstLeaveByEngine::anAbsentOffsetBlocksTheClockAndKeepsTheNumeral()
{
    // C1, the whole of it. K7 blocks the clock-dependent half; the numeral is
    // ship-time minute arithmetic with no clock read in it, so an unknown offset
    // cannot make it wrong.
    LeaveByInputs in = halifax();
    in.segmentTimeOffsetMin.reset();
    const LeaveBySnapshot out = computeLeaveBy(in, shipClockAt(887), QDateTime());
    QVERIFY(out.hasLeaveBy);
    QCOMPARE(out.leaveByText, QStringLiteral("3:57"));
    QCOMPARE(out.clockLine, QStringLiteral("ship clock unknown"));
    QVERIFY(!out.slackLive);
    QCOMPARE(out.slackMin, 0);
    QCOMPARE(out.journeyProgress, 0.0);
    QVERIFY(out.slackLine.isEmpty());
}

void TstLeaveByEngine::anAbsentOffsetOnASeaDayStillNamesTheUnknownClock()
{
    LeaveByInputs in = halifax();
    in.dayKind = QStringLiteral("sea");
    in.segmentTimeOffsetMin.reset();
    const LeaveBySnapshot out = computeLeaveBy(in, shipClockAt(887), QDateTime());
    QVERIFY(!out.hasLeaveBy);
    QVERIFY(!out.slackLive);
    QCOMPARE(out.clockLine, QStringLiteral("ship clock unknown"));
}

void TstLeaveByEngine::theUtcDateIsNeverTheShipDate()
{
    // K30, and the trap it exists for. 01:00Z on the 28th is 22:00 on the 27th
    // in ship time, so a comparison against the UTC date would call this live.
    const QDateTime utc(QDate(2026, 9, 28), QTime(1, 0), QTimeZone::UTC);
    const LeaveBySnapshot out = computeLeaveBy(halifax(), utc, QDateTime());
    QCOMPARE(utc.date(), QDate(2026, 9, 28));
    QVERIFY(!out.slackLive);
    QCOMPARE(out.clockLine, QStringLiteral("10:00 ship time"));
}

void TstLeaveByEngine::shipMidnightIsLiveAndTheMinuteBeforeIsNot()
{
    const LeaveBySnapshot start = computeLeaveBy(halifax(), shipClockAt(0), QDateTime());
    QVERIFY(start.slackLive);
    QCOMPARE(start.clockLine, QStringLiteral("12:00 ship time"));
    QCOMPARE(start.slackMin, 957);

    const LeaveBySnapshot before =
        computeLeaveBy(halifax(), shipClockAt(1439, -180, QDate(2026, 9, 27)), QDateTime());
    QVERIFY(!before.slackLive);
    QCOMPARE(before.slackMin, 0);
}

void TstLeaveByEngine::anInvalidInstantIsNoClock()
{
    // Error. An unset instant paints no clock rather than the epoch or a bare
    // label with nothing in front of it.
    const LeaveBySnapshot out = computeLeaveBy(halifax(), QDateTime(), QDateTime());
    QVERIFY(out.hasLeaveBy);
    QVERIFY(!out.slackLive);
    QVERIFY(out.clockLine.isEmpty());
    QVERIFY(out.deviceClockLine.isEmpty());
    QCOMPARE(out.slackMin, 0);
}

void TstLeaveByEngine::ladderOfTheThreeBands()
{
    QCOMPARE(ladderOf(31), QStringLiteral("ok"));
    QCOMPARE(ladderOf(29), QStringLiteral("warn"));
    QCOMPARE(ladderOf(-1), QStringLiteral("alert"));
}

void TstLeaveByEngine::ladderOfTheTwoBoundaries()
{
    // K10's two edges, both inclusive on the calmer side.
    QCOMPARE(ladderOf(30), QStringLiteral("ok"));
    QCOMPARE(ladderOf(0), QStringLiteral("warn"));
}

void TstLeaveByEngine::ladderOfTheExtremes()
{
    QCOMPARE(ladderOf(INT_MAX), QStringLiteral("ok"));
    QCOMPARE(ladderOf(INT_MIN), QStringLiteral("alert"));
}

void TstLeaveByEngine::theSlackLineFollowsTheLadder()
{
    // Driven through the engine at three ship clocks, so the line and the band
    // cannot drift apart in the one direction that matters.
    struct Row { int nowShipMin; const char *ladder; const char *line; };
    const QVector<Row> rows{
        {900, "ok", "Plenty of time"},     // 957 - 900 = 57
        {940, "warn", "Leave soon"},       // 17
        {1000, "alert", "Take a taxi"},    // -43
    };
    for (const Row &row : rows) {
        const LeaveBySnapshot out =
            computeLeaveBy(halifax(), shipClockAt(row.nowShipMin), QDateTime());
        QVERIFY2(out.slackLive, row.ladder);
        QCOMPARE(out.ladder, QString::fromLatin1(row.ladder));
        QCOMPARE(out.slackLine, QString::fromLatin1(row.line));
    }
}

void TstLeaveByEngine::theTaxiActionNeedsALiveAlert()
{
    QCOMPARE(computeLeaveBy(halifax(), shipClockAt(1000), QDateTime()).primaryAction,
             QStringLiteral("Take a taxi"));
    QCOMPARE(computeLeaveBy(halifax(), shipClockAt(900), QDateTime()).primaryAction,
             QStringLiteral("Start back"));
    // An alert-shaped slack that is not live is not an alert. The clock says
    // 16:40 on a different ship day, which would be -43 if it counted.
    const LeaveBySnapshot stale =
        computeLeaveBy(halifax(), shipClockAt(1000, -180, QDate(2026, 9, 30)), QDateTime());
    QCOMPARE(stale.ladder, QStringLiteral("ok"));
    QCOMPARE(stale.primaryAction, QStringLiteral("Start back"));
}

void TstLeaveByEngine::journeyProgressIsTheFractionOfTheShoreDay()
{
    // K17. Arrival 480, leave-by 957, now 720: 240 of 477 minutes ashore.
    LeaveByInputs in = halifax();
    in.arrivalMin = 480;
    const LeaveBySnapshot out = computeLeaveBy(in, shipClockAt(720), QDateTime());
    QVERIFY(out.slackLive);
    QVERIFY2(qAbs(out.journeyProgress - (240.0 / 477.0)) < 0.0005,
             qPrintable(QString::number(out.journeyProgress)));
}

void TstLeaveByEngine::journeyProgressIsZeroWithoutALiveClockOrAnArrival()
{
    LeaveByInputs withArrival = halifax();
    withArrival.arrivalMin = 480;
    // Not live: another ship day.
    QCOMPARE(computeLeaveBy(withArrival, shipClockAt(720, -180, QDate(2026, 9, 30)),
                            QDateTime())
                 .journeyProgress,
             0.0);
    // No arrival at all - the fixture path.
    QCOMPARE(computeLeaveBy(halifax(), shipClockAt(720), QDateTime()).journeyProgress, 0.0);
    // No leave-by at all.
    LeaveByInputs sea = withArrival;
    sea.dayKind = QStringLiteral("sea");
    QCOMPARE(computeLeaveBy(sea, shipClockAt(720), QDateTime()).journeyProgress, 0.0);
    // A degenerate window: leave-by at or before arrival, which would divide by
    // zero or go negative.
    LeaveByInputs degenerate = halifax();
    degenerate.arrivalMin = 957;
    QCOMPARE(computeLeaveBy(degenerate, shipClockAt(720), QDateTime()).journeyProgress, 0.0);
    degenerate.arrivalMin = 1000;
    QCOMPARE(computeLeaveBy(degenerate, shipClockAt(720), QDateTime()).journeyProgress, 0.0);
}

void TstLeaveByEngine::journeyProgressClampsBothEnds()
{
    LeaveByInputs in = halifax();
    in.arrivalMin = 480;
    QCOMPARE(computeLeaveBy(in, shipClockAt(400), QDateTime()).journeyProgress, 0.0);
    QCOMPARE(computeLeaveBy(in, shipClockAt(480), QDateTime()).journeyProgress, 0.0);
    QCOMPARE(computeLeaveBy(in, shipClockAt(957), QDateTime()).journeyProgress, 1.0);
    QCOMPARE(computeLeaveBy(in, shipClockAt(1100), QDateTime()).journeyProgress, 1.0);
}

void TstLeaveByEngine::travelMetaNamesTheModeAndTheBuffer()
{
    QCOMPARE(computeLeaveBy(halifax(), shipClockAt(600), QDateTime()).travelMeta,
             QStringLiteral("18 min walk + buffer"));
    LeaveByInputs taxi = halifax();
    taxi.mode = QStringLiteral("taxi");
    QCOMPARE(computeLeaveBy(taxi, shipClockAt(600), QDateTime()).travelMeta,
             QStringLiteral("8 min taxi + buffer"));
}

void TstLeaveByEngine::locationMetaNamesBothModes()
{
    const QString expected = QStringLiteral("18 min walk ") + QChar(0x00B7)
        + QStringLiteral(" 8 min taxi");
    QCOMPARE(computeLeaveBy(halifax(), shipClockAt(600), QDateTime()).locationMeta, expected);
}

void TstLeaveByEngine::locationTitleAndPositionLabelAreFixed()
{
    // K16. No last-known place in this brief, and no fix until the maps brief -
    // on every input, including the ones with no leave-by at all.
    for (const char *kind : {"port", "sea"}) {
        LeaveByInputs in = halifax();
        in.dayKind = QString::fromLatin1(kind);
        const LeaveBySnapshot out = computeLeaveBy(in, shipClockAt(600), QDateTime());
        QVERIFY2(out.locationTitle.isEmpty(), kind);
        QCOMPARE(out.positionLabel, QStringLiteral("No fix"));
    }
}

void TstLeaveByEngine::theDeviceClockIsItsOwnLine()
{
    // The foot Micro. It moves when only the device clock moves, which is what
    // makes a traveler whose phone never left New York able to see the gap.
    const QDateTime ship = shipClockAt(887);
    const LeaveBySnapshot out = computeLeaveBy(
        halifax(), ship, QDateTime(QDate(2026, 9, 28), QTime(13, 47), QTimeZone::UTC));
    QCOMPARE(out.deviceClockLine, QStringLiteral("1:47 phone time"));
    QCOMPARE(out.clockLine, QStringLiteral("2:47 ship time"));

    const LeaveBySnapshot moved = computeLeaveBy(
        halifax(), ship, QDateTime(QDate(2026, 9, 28), QTime(9, 5), QTimeZone::UTC));
    QCOMPARE(moved.deviceClockLine, QStringLiteral("9:05 phone time"));
    QCOMPARE(moved.clockLine, out.clockLine);
}

void TstLeaveByEngine::rowsAreInOrderAndOmitTheZeroes()
{
    // app-spec 6.2's column, top to bottom. A zero tender, queue or contingency
    // is not a row: printing "tender 0" invites the reader to believe there was
    // a tender.
    const LeaveBySnapshot plain = computeLeaveBy(halifax(), shipClockAt(600), QDateTime());
    QCOMPARE(rowLabels(plain),
             QStringList({QStringLiteral("all aboard"), QStringLiteral("walk"),
                          QStringLiteral("your buffer"), QStringLiteral("leave by")}));
    QCOMPARE(rowText(plain, "all aboard"), QStringLiteral("4:30"));
    QCOMPARE(rowText(plain, "leave by"), QStringLiteral("3:57"));
    QCOMPARE(rowText(plain, "walk"), QString(QChar(0x2212)) + QStringLiteral("18"));

    LeaveByInputs full = halifax();
    full.mode = QStringLiteral("taxi");
    full.tender = true;
    full.tenderBackMin = 20;
    full.gangwayQueueMin = 12;
    const LeaveBySnapshot rich = computeLeaveBy(full, shipClockAt(600), QDateTime());
    QCOMPARE(rowLabels(rich),
             QStringList({QStringLiteral("all aboard"), QStringLiteral("tender"),
                          QStringLiteral("queue"), QStringLiteral("taxi"),
                          QStringLiteral("your buffer"), QStringLiteral("contingency"),
                          QStringLiteral("leave by")}));
    QCOMPARE(rowText(rich, "tender"), QString(QChar(0x2212)) + QStringLiteral("20"));
    QCOMPARE(rowText(rich, "contingency"), QString(QChar(0x2212)) + QStringLiteral("5"));

    // The same rule reaches the buffer and the mode leg: a zero-minute
    // subtraction is not a row anywhere in the column, so the reader never sees
    // a line that explains nothing.
    LeaveByInputs bare = halifax();
    bare.bufferMin = 0;
    bare.walkMin = 0;
    QCOMPARE(rowLabels(computeLeaveBy(bare, shipClockAt(600), QDateTime())),
             QStringList({QStringLiteral("all aboard"), QStringLiteral("leave by")}));
}

void TstLeaveByEngine::rowsAreEmptyWithoutALeaveBy()
{
    LeaveByInputs in = halifax();
    in.packHit = false;
    QVERIFY(computeLeaveBy(in, shipClockAt(600), QDateTime()).rows.isEmpty());
}

void TstLeaveByEngine::theRowMinutesAlwaysSumToTheSubtraction()
{
    // The invariant, not one case: whatever the mode and whichever optional
    // legs exist, the printed column adds up to the difference it explains. A
    // row the arithmetic forgets, or one it prints twice, fails here.
    QVector<LeaveByInputs> table;
    for (const char *mode : {"walk", "taxi"}) {
        for (const bool tender : {false, true}) {
            for (const int queue : {0, 12}) {
                for (const int buffer : {0, 15, 40}) {
                    LeaveByInputs in = halifax();
                    in.mode = QString::fromLatin1(mode);
                    in.tender = tender;
                    in.tenderBackMin = 20;
                    in.gangwayQueueMin = queue;
                    in.bufferMin = buffer;
                    table.append(in);
                }
            }
        }
    }
    for (const LeaveByInputs &in : table) {
        const LeaveBySnapshot out = computeLeaveBy(in, shipClockAt(600), QDateTime());
        QVERIFY(out.hasLeaveBy);
        int subtracted = 0;
        for (const SubtractionRow &row : out.rows) {
            if (row.label == QStringLiteral("all aboard")) {
                QCOMPARE(row.minutes, 990);
                continue;
            }
            if (row.label == QStringLiteral("leave by")) {
                QCOMPARE(row.minutes, out.leaveByMin);
                continue;
            }
            QVERIFY2(row.minutes > 0, qPrintable(row.label));
            subtracted += row.minutes;
        }
        QCOMPARE(subtracted, 990 - out.leaveByMin);
    }
}

void TstLeaveByEngine::theInputsHashIsStableAndFieldSensitive()
{
    // PR 5 writes the cache only when this changes, so a field the hash cannot
    // see is a field whose edit never reaches disk.
    const QDateTime now = shipClockAt(600);
    const QString base = computeLeaveBy(halifax(), now, QDateTime()).inputsHash;
    QVERIFY(!base.isEmpty());
    QCOMPARE(computeLeaveBy(halifax(), now, QDateTime()).inputsHash, base);
    // The hash is over the inputs, not over the clock: the 1 s tick must not
    // rewrite the file every second.
    QCOMPARE(computeLeaveBy(halifax(), shipClockAt(601), QDateTime()).inputsHash, base);

    QVector<LeaveByInputs> variants;
    LeaveByInputs v = halifax();
    v.dayKind = QStringLiteral("sea");                       variants.append(v);
    v = halifax(); v.date = QDate(2026, 9, 29);              variants.append(v);
    v = halifax(); v.segmentTimeOffsetMin = -120;               variants.append(v);
    v = halifax(); v.segmentTimeOffsetMin.reset();              variants.append(v);
    v = halifax(); v.allAboardMin = 991;                     variants.append(v);
    v = halifax(); v.allAboardMin.reset();                   variants.append(v);
    v = halifax(); v.arrivalMin = 480;                       variants.append(v);
    v = halifax(); v.tender = true;                          variants.append(v);
    v = halifax(); v.tenderBackMin = 20;                     variants.append(v);
    v = halifax(); v.gangwayQueueMin = 12;                   variants.append(v);
    v = halifax(); v.packHit = false;                        variants.append(v);
    v = halifax(); v.walkMin = 19;                           variants.append(v);
    v = halifax(); v.taxiMin = 9;                            variants.append(v);
    v = halifax(); v.contingencyWalkMin = 3;                 variants.append(v);
    v = halifax(); v.contingencyTaxiMin = 6;                 variants.append(v);
    v = halifax(); v.portAgent = QStringLiteral("+1 902");   variants.append(v);
    v = halifax(); v.bufferMin = 20;                         variants.append(v);
    v = halifax(); v.mode = QStringLiteral("taxi");          variants.append(v);

    QStringList seen{base};
    for (const LeaveByInputs &variant : variants) {
        const QString hash = computeLeaveBy(variant, now, QDateTime()).inputsHash;
        QVERIFY2(!seen.contains(hash), qPrintable(hash));
        seen.append(hash);
    }
}

void TstLeaveByEngine::theEngineHeaderIsNotAQtObject()
{
    // Plane 4 purity. A UI or network type here would put the subtraction on the
    // wrong side of the layering and would drag Qt6::Network into Domain, which
    // client/CMakeLists.txt fails the build over.
    const QString header =
        withoutComments(readSource(QStringLiteral("features/leave-by/LeaveByEngine.h")));
    QVERIFY(!header.isEmpty());
    for (const QString &banned : {QStringLiteral("QObject"), QStringLiteral("Q_OBJECT"),
                                  QStringLiteral("QWidget"), QStringLiteral("QQuick"),
                                  QStringLiteral("QNetwork")}) {
        QVERIFY2(!header.contains(banned), qPrintable(banned));
    }
}

void TstLeaveByEngine::theEngineCallsTimeDomainAndKeepsNoClockBody()
{
    // Guard A and Guard B, this file's share. The engine reaches the canonical
    // clock by name; a second body here would be the K22 defect one plane down.
    const QString body =
        withoutComments(readSource(QStringLiteral("features/leave-by/LeaveByEngine.cpp")));
    QVERIFY(!body.isEmpty());
    QVERIFY(body.contains(QStringLiteral("TimeDomain::formatShip12")));
    QVERIFY(body.contains(QStringLiteral("TimeDomain::shipTime")));
    for (const QString &shape : {QStringLiteral("% 12"), QStringLiteral("+ 11"),
                                 QStringLiteral(".at(2)"), QStringLiteral("left(2)"),
                                 QStringLiteral("mid(3, 2)"), QStringLiteral("\":\""),
                                 QStringLiteral("':'"), QStringLiteral("QRegularExpression"),
                                 QStringLiteral("\"AM\""), QStringLiteral("\"PM\"")}) {
        QVERIFY2(!body.contains(shape), qPrintable(shape));
    }
    // Pure: no clock of its own, no file, no settings. Both instants arrive as
    // arguments, which is what makes every case above drivable.
    for (const QString &banned : {QStringLiteral("currentDateTime"),
                                  QStringLiteral("currentTime"), QStringLiteral("QFile"),
                                  QStringLiteral("QSet") + QStringLiteral("tings"), QStringLiteral("QTimer")}) {
        QVERIFY2(!body.contains(banned), qPrintable(banned));
    }
}

void TstLeaveByEngine::theEngineSourcesStayAscii()
{
    // The middle dot and the minus are code points, never literal bytes, so no
    // compiler codepage guess can change what is painted.
    for (const QString &relative : {QStringLiteral("features/leave-by/LeaveByEngine.h"),
                                    QStringLiteral("features/leave-by/LeaveByEngine.cpp"),
                                    QStringLiteral("kit/LeaveByTypes.h")}) {
        const QString body = readSource(relative);
        QVERIFY(!body.isEmpty());
        for (const QChar ch : body)
            QVERIFY2(ch.unicode() < 128, qPrintable(relative));
    }
    const QString body = readSource(QStringLiteral("features/leave-by/LeaveByEngine.cpp"));
    QVERIFY(body.contains(QStringLiteral("0x00B7")));
    QVERIFY(body.contains(QStringLiteral("0x2212")));
}

void TstLeaveByEngine::theInputsCarryNoGangwayOpenAndNoTenderOut()
{
    // K5, K9, and Brief 12 K10, as structure rather than as a case: gangway_open
    // is display only, and tender_out_min is product 6.1's outbound leg. Neither
    // can be subtracted by accident if neither can be read.
    const QString header =
        withoutComments(readSource(QStringLiteral("kit/LeaveByTypes.h")));
    QVERIFY(!header.isEmpty());
    QVERIFY(!header.contains(QStringLiteral("gangwayOpen")));
    QVERIFY(!header.contains(QStringLiteral("tenderOut")));
    // And the terms that must be there, so a silent rename cannot pass the two
    // absences above.
    for (const QString &field : {QStringLiteral("dayKind"), QStringLiteral("segmentTimeOffsetMin"),
                                 QStringLiteral("allAboardMin"), QStringLiteral("arrivalMin"),
                                 QStringLiteral("tenderBackMin"),
                                 QStringLiteral("gangwayQueueMin"), QStringLiteral("packHit"),
                                 QStringLiteral("walkMin"), QStringLiteral("taxiMin"),
                                 QStringLiteral("contingencyWalkMin"),
                                 QStringLiteral("contingencyTaxiMin"),
                                 QStringLiteral("bufferMin"), QStringLiteral("mode")}) {
        QVERIFY2(header.contains(field), qPrintable(field));
    }
    // No second representation of one fact: the offset is a std::optional, and
    // an offsetKnown bool beside it is the shape Brief 12 PR 5 removed.
    QVERIFY(!header.contains(QStringLiteral("offsetKnown")));
}

void TstLeaveByEngine::theEngineVersionLivesBesideTheRules()
{
    // A formula edit and the constant that invalidates cached snapshots sit in
    // one file, so the bump cannot be forgotten in another.
    const QString types =
        withoutComments(readSource(QStringLiteral("kit/LeaveByTypes.h")));
    QVERIFY(types.contains(QStringLiteral("kEngineVersion")));
    const QString engine =
        withoutComments(readSource(QStringLiteral("features/leave-by/LeaveByEngine.h")));
    QVERIFY2(engine.contains(QStringLiteral("LeaveByTypes.h")),
             "the engine must include the types file that holds kEngineVersion");
    const QString cache = readSource(QStringLiteral("features/leave-by/LeaveByCache.h"));
    QVERIFY2(!cache.contains(QStringLiteral("kEngineVersion")),
             "the version constant belongs in kit with the snapshot types");
}

QTEST_MAIN(TstLeaveByEngine)
#include "tst_leave_by_engine.moc"
