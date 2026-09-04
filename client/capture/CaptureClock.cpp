#include "capture/CaptureClock.h"

DayStamp dayStampFrom(const DayIdentityRow *day)
{
    DayStamp out;
    out.offsetSource = QStringLiteral("unknown");
    if (!day)
        return out;
    out.date = day->date.toString(Qt::ISODate);
    out.dayId = day->id;
    out.portName = day->portName;
    if (day->segmentTimeOffsetMin.has_value()) {
        out.shipOffsetMin = *day->segmentTimeOffsetMin;
        out.offsetSource = QStringLiteral("day_field");
    }
    return out;
}

ClockStamp stamp(const ClockInput &in)
{
    ClockStamp out;
    out.wallAt = in.wall;
    const bool known = in.offsetSource == QLatin1String("day_field");
    out.source = known ? QStringLiteral("day_field") : QStringLiteral("unknown");
    out.confidence = known ? 0.4 : 0.0;
    // Plain QDateTime add, not TimeDomain::shipTime: Guard A names that call
    // site as LeaveByEngine only.
    out.shipAt = in.utc.toUTC().addSecs(static_cast<qint64>(in.dayOffsetMin) * 60);
    if (known)
        out.detectedOffsetMin = in.wall.offsetFromUtc() / 60 - in.dayOffsetMin;
    return out;
}
