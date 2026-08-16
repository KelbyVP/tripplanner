#include "CaptureClock.h"

namespace {

DayStamp mapOffset(const QJsonObject &extra, const int *fixtureOffset)
{
    DayStamp stamp;
    const QJsonValue value = extra.value(QStringLiteral("ship_time_offset_min"));
    // A present 0 is a hit; only a missing or non-number key falls through.
    if (value.isDouble()) {
        stamp.shipOffsetMin = value.toInt();
        stamp.offsetSource = QStringLiteral("day_field");
        return stamp;
    }
    if (fixtureOffset) {
        stamp.shipOffsetMin = *fixtureOffset;
        stamp.offsetSource = QStringLiteral("day_field");
        return stamp;
    }
    stamp.shipOffsetMin = 0;
    stamp.offsetSource = QStringLiteral("unknown");
    return stamp;
}

} // namespace

DayStamp resolveDayOffset(const QJsonObject &extra)
{
    return mapOffset(extra, nullptr);
}

DayStamp resolveDayOffset(const QJsonObject &extra, int fixtureOffset)
{
    return mapOffset(extra, &fixtureOffset);
}

ClockStamp stampClock(const ClockInput &in)
{
    ClockStamp out;
    out.wallAt = in.wall;
    const bool dayField = in.offsetSource == QLatin1String("day_field");
    out.source = dayField ? QStringLiteral("day_field") : QStringLiteral("unknown");
    out.confidence = dayField ? 0.4 : 0.0;
    out.shipAt = in.utc.addSecs(static_cast<qint64>(in.dayOffsetMin) * 60);
    if (dayField)
        out.detectedOffsetMin = (in.wall.offsetFromUtc() / 60) - in.dayOffsetMin;
    else
        out.detectedOffsetMin = 0;
    return out;
}
