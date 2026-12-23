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
        hashPart(in.segmentTimeOffsetMin),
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

struct TravelMode {
    bool taxi = false;
    int modeMin = 0;
    int contingencyMin = 0;
};

void applyShipClock(LeaveBySnapshot &out, const LeaveByInputs &in, const QDateTime &nowUtc, int *nowShipMin)
{
    *nowShipMin = -1;
    if (in.segmentTimeOffsetMin) {
        const QDateTime shipNow = TimeDomain::shipTime(nowUtc, *in.segmentTimeOffsetMin);
        *nowShipMin = minutesOfDay(shipNow);
        if (*nowShipMin >= 0) {
            out.clockLine =
                TimeDomain::formatShip12(*nowShipMin) + QLatin1String(" ship time");
            out.slackLive = shipNow.date() == in.date;
        }
    } else {
        out.clockLine = QStringLiteral("ship clock unknown");
    }
}

void applyDeviceClock(LeaveBySnapshot &out, const QDateTime &nowDeviceLocal)
{
    const int deviceMin = minutesOfDay(nowDeviceLocal);
    if (deviceMin >= 0) {
        out.deviceClockLine =
            TimeDomain::formatShip12(deviceMin) + QLatin1String(" phone time");
    }
}

TravelMode modeOf(const LeaveByInputs &in)
{
    TravelMode mode;
    mode.taxi = isTaxi(in);
    mode.modeMin = mode.taxi ? in.taxiMin : in.walkMin;
    mode.contingencyMin = mode.taxi ? in.contingencyTaxiMin : in.contingencyWalkMin;
    return mode;
}

void applyPackLines(LeaveBySnapshot &out, const LeaveByInputs &in, const TravelMode &mode)
{
    if (!in.packHit)
        return;
    out.travelMeta = QStringLiteral("%1 min %2 + buffer")
                         .arg(mode.modeMin)
                         .arg(mode.taxi ? QStringLiteral("taxi") : QStringLiteral("walk"));
    out.locationMeta = QStringLiteral("%1 min walk %2 %3 min taxi")
                           .arg(in.walkMin)
                           .arg(QChar(0x00B7))
                           .arg(in.taxiMin);
}

bool hasDepartureDeadlineKind(const QString &dayKind)
{
    // Vocabulary day_kind_flags (`has_departure_deadline: true` for "port") plus
    // traveler-created flight/train/transit departure deadlines.
    return dayKind == QLatin1String("port")
        || dayKind == QLatin1String("flight")
        || dayKind == QLatin1String("train")
        || dayKind == QLatin1String("rail")
        || dayKind == QLatin1String("transit")
        || dayKind == QLatin1String("departure");
}

void applyLeaveBy(LeaveBySnapshot &out, const LeaveByInputs &in, const TravelMode &mode)
{
    if (in.allAboardMin)
        out.allAboardText = TimeDomain::formatShip12(*in.allAboardMin);

    const bool deadlineDay = hasDepartureDeadlineKind(in.dayKind);
    out.hasLeaveBy = deadlineDay && in.allAboardMin.has_value() && in.packHit;
    if (deadlineDay && !in.allAboardMin)
        out.unavailableReason = QStringLiteral("all aboard time unknown");
    else if (deadlineDay && !in.packHit)
        out.unavailableReason = QStringLiteral("walk time unknown");

    if (!out.hasLeaveBy)
        return;
    const int travel = mode.modeMin + mode.contingencyMin + in.bufferMin
        + (in.tender ? in.tenderBackMin : 0) + in.gangwayQueueMin;
    const int leaveByMin = *in.allAboardMin - travel;
    if (leaveByMin < 0) {
        out.hasLeaveBy = false;
        out.unavailableReason = QStringLiteral("not enough time ashore");
        return;
    }
    out.leaveByMin = leaveByMin;
    out.leaveByText = TimeDomain::formatShip12(leaveByMin);
    out.rows.append({QStringLiteral("all aboard"), *in.allAboardMin, out.allAboardText});
    appendSubtraction(out.rows, QStringLiteral("tender"), in.tender ? in.tenderBackMin : 0);
    appendSubtraction(out.rows, QStringLiteral("queue"), in.gangwayQueueMin);
    appendSubtraction(out.rows, mode.taxi ? QStringLiteral("taxi") : QStringLiteral("walk"), mode.modeMin);
    appendSubtraction(out.rows, QStringLiteral("your buffer"), in.bufferMin);
    appendSubtraction(out.rows, QStringLiteral("contingency"), mode.contingencyMin);
    out.rows.append({QStringLiteral("leave by"), leaveByMin, out.leaveByText});
}

void applySlack(LeaveBySnapshot &out, int nowShipMin)
{
    if (!out.hasLeaveBy || !out.slackLive)
        return;
    out.slackMin = out.leaveByMin - nowShipMin;
    out.ladder = ladderOf(out.slackMin);
    if (out.ladder == QLatin1String("ok"))
        out.slackLine = QStringLiteral("Plenty of time");
    else if (out.ladder == QLatin1String("warn"))
        out.slackLine = QStringLiteral("Leave soon");
    else
        out.slackLine = QStringLiteral("Take a taxi");
}

void applyProgress(LeaveBySnapshot &out, const LeaveByInputs &in, int nowShipMin)
{
    if (out.hasLeaveBy && out.slackLive && in.arrivalMin && out.leaveByMin > *in.arrivalMin) {
        out.journeyProgress = qBound(0.0,
                                     double(nowShipMin - *in.arrivalMin)
                                         / double(out.leaveByMin - *in.arrivalMin),
                                     1.0);
    }
}

} // namespace

QString primaryActionFor(const QString &ladder)
{
    return ladder == QLatin1String("alert") ? QStringLiteral("Take a taxi")
                                            : QStringLiteral("Start back");
}

LeaveBySnapshot computeLeaveBy(const LeaveByInputs &in,
                               const QDateTime &nowUtc,
                               const QDateTime &nowDeviceLocal)
{
    LeaveBySnapshot out;
    out.portAgent = in.portAgent;
    out.positionLabel = QStringLiteral("No fix");
    out.inputsHash = inputsHashOf(in);

    int nowShipMin = -1;
    applyShipClock(out, in, nowUtc, &nowShipMin);
    applyDeviceClock(out, nowDeviceLocal);
    const TravelMode mode = modeOf(in);
    applyPackLines(out, in, mode);
    applyLeaveBy(out, in, mode);
    applySlack(out, nowShipMin);
    out.primaryAction = primaryActionFor(out.slackLive ? out.ladder : QString());
    applyProgress(out, in, nowShipMin);
    return out;
}
