#pragma once

#include "capture/CaptureIndex.h"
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
/// Echo guard: a GNSS stamp equal to wall_ms is a copy, not corroboration.
QString gnssTrustedSource(qint64 fixMs, qint64 wallMs);
/// R1/R2/R5 stay off on Windows until W4 measures QueryInterruptTime.
bool clockJumpRungsAvailable();

ClockObservation clockFromAnchor(const ClockAnchor &a);
ClockAnchor anchorFromClock(const ClockObservation &obs);
QVector<ClockAnchor> anchorsFromClocks(const QVector<ClockObservation> &clocks);

ClockAnchor sampleAnchor(IPlatformServices &platform, qint64 wallMs,
                         int tzOffsetMin, std::optional<int> shipOffsetMin,
                         qint64 trustedMs = 0,
                         const QString &trustedSource = QString(),
                         qint64 uncertaintyMs = 0);
