#pragma once

#include <QDate>
#include <QDateTime>
#include <QString>
#include <QVector>

#include <optional>

/// Brief 13 K5, K6, K9, K10, K11, K15, K16, K17. The one leave-by authority.
///
/// Pure, following AshoreWindow: no QObject, no Qt UI type, no network, no file,
/// and no wall clock of its own - both instants arrive as arguments, which is
/// the whole injection seam. There is no second implementation on the server:
/// three of the six terms below (the buffer, the mode, and the curated walk and
/// taxi minutes) exist only on the device, and no server surface reads a
/// leave-by, so a server twin would have no reader.
///
/// The h12 clock is TimeDomain's. This file calls it and never spells it.

/// One printed line of the subtraction column (app-spec 6.2). `minutes` is the
/// number the line is about - a clock for the two bookend rows, a duration for
/// the subtractions between them - and `text` is what the column paints.
struct SubtractionRow
{
    QString label;
    int minutes{0};
    QString text;
};

/// Value equality, so a caller can ask whether the column actually moved.
/// The one-second tick recomputes the whole snapshot; without this the list
/// model would reset under the reader's finger every second for a column that
/// did not change, and the fixtureChanged repaint would fire with it.
inline bool operator==(const SubtractionRow &a, const SubtractionRow &b)
{
    return a.label == b.label && a.minutes == b.minutes && a.text == b.text;
}

inline bool operator!=(const SubtractionRow &a, const SubtractionRow &b)
{
    return !(a == b);
}

/// Every term of K9's formula, and nothing else.
///
/// days.gangway_open is deliberately absent: it is display only and is never
/// subtracted (K5, K9, Brief 12 K10). So is days.tender_out_min, which is
/// product 6.1's outbound leg rather than a leave-by term. A field that cannot
/// be read cannot be subtracted by accident.
///
/// The offset is a std::optional and there is no offsetKnown bool beside it:
/// two representations of one fact is the defect Brief 12 PR 5 removed.
struct LeaveByInputs
{
    QString dayKind;
    QDate date;
    std::optional<int> shipTimeOffsetMin;
    std::optional<int> allAboardMin;
    std::optional<int> arrivalMin;
    bool tender{false};
    int tenderBackMin{0};
    int gangwayQueueMin{0};
    bool packHit{false};
    int walkMin{0};
    int taxiMin{0};
    int contingencyWalkMin{0};
    int contingencyTaxiMin{0};
    QString portAgent;
    int bufferMin{15};
    QString mode{QStringLiteral("walk")};
};

/// One screen paint. Every string here is bound; no caller composes a second.
struct LeaveBySnapshot
{
    bool hasLeaveBy{false};
    bool slackLive{false};
    QString unavailableReason;
    int leaveByMin{0};
    int slackMin{0};
    QString ladder{QStringLiteral("ok")};
    QString leaveByText;
    QString allAboardText;
    QString travelMeta;
    QString locationTitle;
    QString locationMeta;
    QString slackLine;
    QString clockLine;
    QString deviceClockLine;
    QString positionLabel;
    QString primaryAction;
    QString portAgent;
    double journeyProgress{0.0};
    QVector<SubtractionRow> rows;
    QString inputsHash;
    /// Brief 13 K18, PR 7a. Whether a local alarm is actually standing:
    /// "on" | "off-no-permission" | "not-scheduled". The engine never sets it -
    /// it is the operating system's answer, filled in by LeaveByNotifier - and
    /// it defaults to the honest one, so a screen that never asked cannot paint
    /// an alarm nobody set. It is deliberately absent from the cache body:
    /// remembering it would let yesterday's permission paint today's page.
    QString alarmState{QStringLiteral("not-scheduled")};
};

/// Bump when any rule below changes. It lives here, beside the rules it
/// versions, rather than in the cache header, so a formula edit and the constant
/// that invalidates every stored snapshot sit in one file. It is part of
/// inputsHash, so a bump is what makes yesterday's cached hash stop matching.
constexpr int kEngineVersion = 1;

/// The rules, in order (Brief 13 K9, K10, K16, K17):
///
///   R0  modeMin        = (mode == taxi) ? taxiMin : walkMin
///       contingencyMin = (mode == taxi) ? contingencyTaxiMin : contingencyWalkMin
///   R1  offset present -> shipNow = TimeDomain::shipTime(nowUtc, offset)
///                         clockLine = h12(nowShipMin) + " ship time"
///                         slackLive = shipNow.isValid() && shipNow.date() == date
///       offset absent  -> clockLine = "ship clock unknown", slackLive = false
///                         (K7: never 0, never UTC, never the device zone)
///   R2  hasLeaveBy = port day && allAboardMin && packHit           (K6 + K11)
///   R3  travel     = modeMin + contingencyMin + bufferMin
///                    + (tender ? tenderBackMin : 0) + gangwayQueueMin
///       leaveByMin = allAboardMin - travel; negative is not a leave-by
///   R4  slack and ladder only when hasLeaveBy && slackLive         (K10)
///   R5  primaryAction = live alert ? "Take a taxi" : "Start back"
///   R6  journeyProgress, clamped, or 0                            (K17)
///
/// The asymmetry in R1 is deliberate and is the C1 ruling: the numeral is
/// ship-time minute arithmetic with no clock read in it, so an unknown offset
/// blocks the slack, the ladder and the progress arc, and never the numeral.
LeaveBySnapshot computeLeaveBy(const LeaveByInputs &in,
                               const QDateTime &nowUtc,
                               const QDateTime &nowDeviceLocal);

/// R5's one decision, public and free for the same reason ladderOf is: the
/// look-locked paint has to reach it too (a control that flipped to the taxi on
/// the day of sailing would not be a still frame), and spelling the two words a
/// second time over there would be the copy this brief keeps removing.
/// "alert" -> "Take a taxi", anything else -> "Start back".
QString primaryActionFor(const QString &ladder);

/// K10's one threshold, spelled once, beside the one function that reads it.
/// It is public because the demo lever needs a slack that lands in each band,
/// and a hand-written 30 over there would be a second copy of this boundary -
/// which is what the two deleted threshold blocks in LeaveByViewModel were.
constexpr int kCalmFromMin = 30;

/// Public and free on purpose: Brief 14 K9 reuses this ladder over a stored
/// slack_minutes with no live clock. Do not move it onto a ViewModel.
/// >= kCalmFromMin -> ok, >= 0 -> warn, else alert (K10).
QString ladderOf(int slackMin);
