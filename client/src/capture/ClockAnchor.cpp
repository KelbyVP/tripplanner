#include "ClockAnchor.h"

#include <QUuid>

qint64 bootWall(const ClockAnchor &anchor)
{
    return anchor.wallMs - anchor.monoMs;
}

qint64 jumpMs(const ClockAnchor &from, const ClockAnchor &to)
{
    return bootWall(to) - bootWall(from);
}

ClockAnchor makeAnchor(const AnchorWriteInput &in)
{
    ClockAnchor a;
    a.id = in.id.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : in.id;
    a.bootId = in.bootId;
    a.monoMs = in.monoMs;
    a.wallMs = in.wallMs;
    a.trustedMs = in.trustedMs;
    a.uncertaintyMs = in.uncertaintyMs;
    a.tzOffsetMin = in.tzOffsetMin;
    a.shipOffsetMin = in.shipOffsetMin;
    a.hasShipOffset = in.hasShipOffset;
    a.trustedSource = in.trustedSource.isEmpty() ? QStringLiteral("none") : in.trustedSource;
    // An echoed GNSS stamp copies the wall clock. It is not a second source.
    if (a.trustedSource == QLatin1String("gnss") && a.trustedMs == a.wallMs)
        a.trustedSource = QStringLiteral("none");
    return a;
}
