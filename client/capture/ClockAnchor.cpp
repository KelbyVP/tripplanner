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

bool clockJumpRungsAvailable()
{
#ifdef Q_OS_WIN
    // W4, 2026-09-03. K39 needs a counter that INCLUDES sleep, and Microsoft
    // documents QueryInterruptTime as exactly that (the unbiased pair is the
    // one that excludes it). The documented direction is settled. What is not
    // settled is the measurement: the probe machine had 96.25 h of uptime and
    // zero accumulated sleep, so biased minus unbiased read -1 ms and could not
    // discriminate. A null is not a pass, so the gate stays shut.
    // See design-brief-15-capture section 9 for the numbers and the measurement
    // that would settle it.
    return false;
#else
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
