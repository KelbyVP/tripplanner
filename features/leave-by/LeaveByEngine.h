#pragma once

#include "LeaveByTypes.h"
#include "SlackLadder.h"

#include <QDateTime>
#include <QString>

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
/// Snapshot types and kEngineVersion live in kit so Client can store them
/// without including this Feature header. Bump kEngineVersion there when any
/// rule below changes.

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
