#pragma once

#include <QString>

/// One clocks[] row that is a clock sample, not a capture observation.
struct ClockAnchor {
    QString id;
    QString bootId;
    qint64 monoMs{0};
    qint64 wallMs{0};
    qint64 trustedMs{0};
    QString trustedSource;
    qint64 uncertaintyMs{0};
    int tzOffsetMin{0};
    int shipOffsetMin{0};
    bool hasShipOffset{false};
};

struct AnchorWriteInput {
    QString id;
    QString bootId;
    qint64 monoMs{0};
    qint64 wallMs{0};
    qint64 trustedMs{0};
    QString trustedSource;
    qint64 uncertaintyMs{0};
    int tzOffsetMin{0};
    int shipOffsetMin{0};
    bool hasShipOffset{false};
};

/// wall_ms − mono_ms. A change inside one boot is the jump.
qint64 bootWall(const ClockAnchor &anchor);

/// Signed jump from a to b. Callers must already share a boot id.
qint64 jumpMs(const ClockAnchor &from, const ClockAnchor &to);

/// GNSS that matches wall time to the millisecond is an echo, not a source.
ClockAnchor makeAnchor(const AnchorWriteInput &in);
