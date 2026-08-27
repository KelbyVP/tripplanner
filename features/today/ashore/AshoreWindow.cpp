#include "AshoreWindow.h"

#include "TimeDomain.h"

#include <QLatin1Char>

namespace AshoreWindow {

QString format(std::optional<int> openMin, std::optional<int> closeMin)
{
    if (!openMin.has_value() || !closeMin.has_value())
        return {}; // K5: one missing bound is no window
    const QString open = TimeDomain::formatShip12(*openMin);
    const QString close = TimeDomain::formatShip12(*closeMin);
    if (open.isEmpty() || close.isEmpty())
        return {}; // K5 again: an out-of-range minute is no window
    // K5 is structural here, not a runtime check: nothing emits the prefix, the
    // first clock, or the dash until both halves exist, so a half sentence is
    // not producible by any input. The dash is U+2013 as a code point, never a
    // literal byte, so no compiler codepage guess can change what is painted.
    return QStringLiteral("ashore ") + open + QLatin1Char(' ')
        + QChar(0x2013) + QLatin1Char(' ') + close;
}

} // namespace AshoreWindow
