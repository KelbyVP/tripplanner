#include "capture/ClockAnchor.h"

#include <QUuid>

qint64 bootWallMs(const ClockAnchor &a)
{
    return a.wallMs - a.monoMs;
}

qint64 jumpMs(const ClockAnchor &a, const ClockAnchor &b)
{
    if (a.bootId != b.bootId)
        return 0;
    return bootWallMs(b) - bootWallMs(a);
}

QString gnssTrustedSource(qint64 fixMs, qint64 wallMs)
{
    if (fixMs == wallMs)
        return QStringLiteral("none");
    return QStringLiteral("gnss");
}

namespace {

/// The one slot. Function-local so it is initialised before any caller can
/// reach it, whatever order the translation units run in.
SleepEvidence &slot()
{
    static SleepEvidence evidence;
    return evidence;
}

} // namespace

void installSleepEvidence(const SleepEvidence &evidence)
{
    slot() = evidence;
}

SleepEvidence installedSleepEvidence()
{
    return slot();
}

bool clockJumpRungsAvailable()
{
#ifdef Q_OS_WIN
    // W4, closed 2026-09-06 by making the app take its own reading.
    //
    // K39 needs a counter that INCLUDES sleep, and Microsoft documents
    // QueryInterruptTime as exactly that (the unbiased pair is the one that
    // excludes it). That half was settled by documentation. The other half
    // never could be: whether a GIVEN machine's counter really behaves that way
    // shows up only on a machine that has slept, and the probe run on
    // 2026-09-03 had 96.25 h of uptime and zero accumulated sleep, so biased
    // minus unbiased read -1 ms and could not discriminate. A null is not a
    // pass, so the gate stayed shut and there was nothing in the app that could
    // ever open it.
    //
    // There is now. `SleepProbe` reads both counters at startup and on every
    // resume and records their difference, which IS accumulated sleep since
    // boot. This answers from that recording: no reading, or a reading below
    // the floor, and the rungs stay off - the same conservative state as
    // before, reached by a mechanism that closes on its own the first time this
    // machine sleeps. A wrong rung is still worse than a missing rung, and
    // nothing here guesses.
    return sleepObserved(installedSleepEvidence());
#else
    // Android reads elapsedRealtimeNanos, documented to count sleep. W4 was
    // only ever a Windows question.
    return true;
#endif
}

ClockObservation clockFromAnchor(const ClockAnchor &a)
{
    ClockObservation obs;
    obs.id = a.id;
    obs.rowKind = QStringLiteral("anchor");
    obs.bootId = a.bootId;
    obs.monoMs = a.monoMs;
    obs.wallMs = a.wallMs;
    obs.trustedMs = a.trustedMs;
    obs.trustedSource = a.trustedSource;
    obs.uncertaintyMs = a.uncertaintyMs;
    obs.tzOffsetMin = a.tzOffsetMin;
    obs.shipOffsetMin = a.shipOffsetMin;
    return obs;
}

ClockAnchor anchorFromClock(const ClockObservation &obs)
{
    ClockAnchor a;
    a.id = obs.id;
    a.bootId = obs.bootId;
    a.monoMs = obs.monoMs;
    a.wallMs = obs.wallMs;
    a.trustedMs = obs.trustedMs;
    a.trustedSource = obs.trustedSource;
    a.uncertaintyMs = obs.uncertaintyMs;
    a.tzOffsetMin = obs.tzOffsetMin;
    a.shipOffsetMin = obs.shipOffsetMin;
    return a;
}

QVector<ClockAnchor> anchorsFromClocks(const QVector<ClockObservation> &clocks)
{
    QVector<ClockAnchor> out;
    for (const ClockObservation &obs : clocks) {
        if (obs.rowKind == QLatin1String("anchor"))
            out.append(anchorFromClock(obs));
    }
    return out;
}

ClockAnchor sampleAnchor(IPlatformServices &platform, qint64 wallMs,
                         int tzOffsetMin, std::optional<int> shipOffsetMin,
                         qint64 trustedMs, const QString &trustedSource,
                         qint64 uncertaintyMs)
{
    ClockAnchor a;
    a.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    a.bootId = platform.bootId();
    a.monoMs = platform.monotonicMs();
    a.wallMs = wallMs;
    a.trustedMs = trustedMs;
    a.trustedSource = trustedSource.isEmpty() ? QStringLiteral("none")
                                              : trustedSource;
    if (a.trustedSource == QLatin1String("gnss"))
        a.trustedSource = gnssTrustedSource(trustedMs, wallMs);
    a.uncertaintyMs = uncertaintyMs;
    a.tzOffsetMin = tzOffsetMin;
    a.shipOffsetMin = shipOffsetMin;
    return a;
}
