#pragma once

#include "capture/CaptureIndex.h"
#include "capture/SleepEvidence.h"
#include "platform/IPlatformServices.h"

#include <QString>
#include <QVector>

#include <optional>

/// K39 anchor row on clocks[]. boot_wall = wall_ms - mono_ms; a change
/// inside one boot_id is the jump. Never interpolate across a jump.

struct ClockAnchor {
    QString id;
    QString bootId;
    qint64 monoMs{0};
    qint64 wallMs{0};
    qint64 trustedMs{0};
    QString trustedSource;
    qint64 uncertaintyMs{0};
    int tzOffsetMin{0};
    std::optional<int> shipOffsetMin;
};

qint64 bootWallMs(const ClockAnchor &a);
/// Signed jump in one boot session. Different boot_id has no arithmetic.
qint64 jumpMs(const ClockAnchor &a, const ClockAnchor &b);
/// The W4 reading this process answers from. `SleepProbe::sample` installs it;
/// nothing else writes it. Absent evidence is the starting state and is what a
/// device that has never been seen to sleep looks like.
///
/// A process-wide value rather than an argument threaded through the ladder,
/// because the ladder asks the question deep inside `rankNeedsDay` and the
/// answer is one fact about the machine, not per call. Written on the GUI
/// thread at startup and on resume, and read on it; not synchronised.
void installSleepEvidence(const SleepEvidence &evidence);
SleepEvidence installedSleepEvidence();

/// Whether rungs R1, R2 and R5 may run. Windows answers from the installed W4
/// reading - see SleepEvidence.h; everywhere else it is true, because Android's
/// elapsedRealtimeNanos counts sleep by documented contract and W4 was only
/// ever a Windows question.
bool clockJumpRungsAvailable();

ClockObservation clockFromAnchor(const ClockAnchor &a);
ClockAnchor anchorFromClock(const ClockObservation &obs);
QVector<ClockAnchor> anchorsFromClocks(const QVector<ClockObservation> &clocks);

/// Every anchor this app writes is untrusted: `trusted_source = none`,
/// `trusted_ms = 0`, `uncertainty_ms = 0`. W5 struck the one source that could
/// have filled them - see the note on `trustRank` in DayShortlist.cpp. There is
/// deliberately no parameter to pass a trusted source through, so no build can
/// stamp one here. The struct's fields stay public - the ledger has to read a
/// row an older build wrote - so what keeps a caller from setting one after the
/// fact is `tst_clock_anchor::noCapturePathCanSetGnssTrust`, a source sweep of
/// every `.cpp` / `.h` under the unique homes and both Feature folders. A
/// future source arrives as a new argument and a new rung, not by reviving
/// this one.
ClockAnchor sampleAnchor(IPlatformServices &platform, qint64 wallMs,
                         int tzOffsetMin, std::optional<int> shipOffsetMin);

class IClock;

/// One untrusted anchor on the index. A missing index or a missing platform
/// writes nothing: there is no stub platform standing in for a session that
/// was never given one.
void writeUntrustedAnchor(CaptureIndex *index, IPlatformServices *platform,
                          const IClock *clock, std::optional<int> shipOffsetMin);
