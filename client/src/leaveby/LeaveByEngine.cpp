#include "LeaveByEngine.h"

#include "TimeDomain.h"

#include <QCryptographicHash>
#include <QLatin1Char>
#include <QLatin1String>
#include <QStringList>
#include <QTime>
#include <QtGlobal>

namespace {

bool isTaxi(const LeaveByInputs &in)
{
    return in.mode == QLatin1String("taxi");
}

/// Minutes since midnight of the wall clock an instant shows, or -1 for an
/// instant that is not a clock at all.
///
/// This is arithmetic on a QTime object, not a clock body: no twelve-hour wrap,
/// no zero pad, no parse and no separator, so it is none of the shapes the
/// Brief 12 guard sweeps for. The wrap and the pad stay in TimeDomain.
int minutesOfDay(const QDateTime &stamp)
{
    if (!stamp.isValid())
        return -1;
    const QTime clock = stamp.time();
    return clock.hour() * 60 + clock.minute();
}

/// One line of the subtraction column, or none at all. A zero-minute leg is not
/// printed: a row reading "tender" with nothing taken off invites the reader to
/// believe there was a tender, and the same is true of every other leg.
void appendSubtraction(QVector<SubtractionRow> &rows, const QString &label, int minutes)
{
    if (minutes <= 0)
        return;
    // U+2212, the typographic minus app-spec 6.2 draws, as a code point so this
    // file stays ASCII and no compiler codepage guess can change the column.
    rows.append({label, minutes, QChar(0x2212) + QString::number(minutes)});
}

QString hashPart(const std::optional<int> &value)
{
    // An absent value is its own token, never 0 - the whole point of the
    // optional is that midnight and "no time given" are different facts.
    return value ? QString::number(*value) : QStringLiteral("?");
}

/// A stable digest of every input the formula reads, and of the formula version
/// itself. PR 5's cache writes only when this changes, so the one-second tick
/// does not rewrite last-good every second; a bumped kEngineVersion invalidates
/// every stored snapshot because it is in here.
QString inputsHashOf(const LeaveByInputs &in)
{
    const QStringList parts{
        QString::number(kEngineVersion),
        in.dayKind,
        in.date.toString(Qt::ISODate),
        hashPart(in.shipTimeOffsetMin),
        hashPart(in.allAboardMin),
        hashPart(in.arrivalMin),
        QString::number(in.tender ? 1 : 0),
        QString::number(in.tenderBackMin),
        QString::number(in.gangwayQueueMin),
        QString::number(in.packHit ? 1 : 0),
        QString::number(in.walkMin),
        QString::number(in.taxiMin),
        QString::number(in.contingencyWalkMin),
        QString::number(in.contingencyTaxiMin),
        in.portAgent,
        QString::number(in.bufferMin),
        in.mode,
    };
    const QByteArray digest =
        QCryptographicHash::hash(parts.join(QLatin1Char('|')).toUtf8(),
                                 QCryptographicHash::Sha256);
    return QString::fromLatin1(digest.toHex());
}

} // namespace

QString primaryActionFor(const QString &ladder)
{
    return ladder == QLatin1String("alert") ? QStringLiteral("Take a taxi")
                                            : QStringLiteral("Start back");
}

QString ladderOf(int slackMin)
{
    if (slackMin >= kCalmFromMin)
        return QStringLiteral("ok");
    if (slackMin >= 0)
        return QStringLiteral("warn");
    return QStringLiteral("alert");
}

LeaveBySnapshot computeLeaveBy(const LeaveByInputs &in,
                               const QDateTime &nowUtc,
                               const QDateTime &nowDeviceLocal)
{
    LeaveBySnapshot out;
    out.portAgent = in.portAgent;
    // K16. No last-known place and no fix until the maps brief, on every input.
    out.positionLabel = QStringLiteral("No fix");
    out.inputsHash = inputsHashOf(in);

    // R1. The ship clock, or the honest absence of one. K7: never 0, never UTC,
    // and never the device zone - an unknown offset blocks the live half and
    // says so, rather than borrowing a clock that would look right and be wrong.
    int nowShipMin = -1;
    if (in.shipTimeOffsetMin) {
        const QDateTime shipNow = TimeDomain::shipTime(nowUtc, *in.shipTimeOffsetMin);
        nowShipMin = minutesOfDay(shipNow);
        if (nowShipMin >= 0) {
            out.clockLine =
                TimeDomain::formatShip12(nowShipMin) + QLatin1String(" ship time");
            // K30. The ship's own calendar day, never the UTC date and never the
            // device's: at 01:00Z with a -180 offset the ship is still yesterday.
            out.slackLive = shipNow.date() == in.date;
        }
    } else {
        out.clockLine = QStringLiteral("ship clock unknown");
    }

    const int deviceMin = minutesOfDay(nowDeviceLocal);
    if (deviceMin >= 0) {
        out.deviceClockLine =
            TimeDomain::formatShip12(deviceMin) + QLatin1String(" phone time");
    }

    // R0. One mode decision, read by the travel sum, the meta line and the rows.
    const bool taxi = isTaxi(in);
    const int modeMin = taxi ? in.taxiMin : in.walkMin;
    const int contingencyMin = taxi ? in.contingencyTaxiMin : in.contingencyWalkMin;

    if (in.packHit) {
        // K15, K16. The engine spells these; no agent and no fixture authors a
        // travel sentence on this path.
        out.travelMeta = QStringLiteral("%1 min %2 + buffer")
                             .arg(modeMin)
                             .arg(taxi ? QStringLiteral("taxi") : QStringLiteral("walk"));
        // U+00B7, the middle dot, as a code point for the same reason as above.
        out.locationMeta = QStringLiteral("%1 min walk %2 %3 min taxi")
                               .arg(in.walkMin)
                               .arg(QChar(0x00B7))
                               .arg(in.taxiMin);
    }

    if (in.allAboardMin)
        out.allAboardText = TimeDomain::formatShip12(*in.allAboardMin);

    // R2. K6 plus K11. A day with no shore, no canonical all-aboard, or no
    // curated minutes has no leave-by, and each of the last two names itself.
    const bool portDay = in.dayKind == QLatin1String("port");
    out.hasLeaveBy = portDay && in.allAboardMin.has_value() && in.packHit;
    if (portDay && !in.allAboardMin)
        out.unavailableReason = QStringLiteral("all aboard time unknown");
    else if (portDay && !in.packHit)
        out.unavailableReason = QStringLiteral("walk time unknown");

    // R3. K9's subtraction. gangway_open is not here on purpose: it is display
    // only. tender_back_min counts only on a tender day (K28).
    if (out.hasLeaveBy) {
        const int travel = modeMin + contingencyMin + in.bufferMin
            + (in.tender ? in.tenderBackMin : 0) + in.gangwayQueueMin;
        const int leaveByMin = *in.allAboardMin - travel;
        if (leaveByMin < 0) {
            // A curated leg longer than the shore day is a pack error. Painting
            // nothing is the safe answer; a negative minute formats to an empty
            // clock while still reading as a valid leave-by everywhere else.
            out.hasLeaveBy = false;
            out.unavailableReason = QStringLiteral("not enough time ashore");
        } else {
            out.leaveByMin = leaveByMin;
            out.leaveByText = TimeDomain::formatShip12(leaveByMin);
            out.rows.append({QStringLiteral("all aboard"), *in.allAboardMin,
                             out.allAboardText});
            appendSubtraction(out.rows, QStringLiteral("tender"),
                              in.tender ? in.tenderBackMin : 0);
            appendSubtraction(out.rows, QStringLiteral("queue"), in.gangwayQueueMin);
            appendSubtraction(out.rows,
                              taxi ? QStringLiteral("taxi") : QStringLiteral("walk"),
                              modeMin);
            // app-spec 6.2 spells this label "your buffer", not "buffer".
            appendSubtraction(out.rows, QStringLiteral("your buffer"), in.bufferMin);
            appendSubtraction(out.rows, QStringLiteral("contingency"), contingencyMin);
            out.rows.append({QStringLiteral("leave by"), leaveByMin, out.leaveByText});
        }
    }

    // R4. K10. Outside a live clock the ladder stays ok and the line stays
    // empty: a slack computed against another day must never look live.
    if (out.hasLeaveBy && out.slackLive) {
        out.slackMin = out.leaveByMin - nowShipMin;
        out.ladder = ladderOf(out.slackMin);
        if (out.ladder == QLatin1String("ok"))
            out.slackLine = QStringLiteral("Plenty of time");
        else if (out.ladder == QLatin1String("warn"))
            out.slackLine = QStringLiteral("Leave soon");
        else
            out.slackLine = QStringLiteral("Take a taxi");
    }

    // R5. The taxi is offered only against a live alert; an alert-shaped stale
    // slack is not an alert, and the ladder above already refused to call it one.
    out.primaryAction = primaryActionFor(out.slackLive ? out.ladder : QString());

    // R6. K17. Time, not GPS, and never a divide by zero: a window that does not
    // open is no progress rather than an infinity.
    if (out.hasLeaveBy && out.slackLive && in.arrivalMin
        && out.leaveByMin > *in.arrivalMin) {
        out.journeyProgress = qBound(0.0,
                                     double(nowShipMin - *in.arrivalMin)
                                         / double(out.leaveByMin - *in.arrivalMin),
                                     1.0);
    }

    return out;
}
