#include "TravelRoutePins.h"

namespace TravelRoutePins {

double pinX(int index, int stopCount, double width)
{
    if (stopCount <= 1)
        return width / 2.0;
    const double usable = width - 64.0;
    const double step = usable / static_cast<double>(stopCount - 1);
    return 32.0 + static_cast<double>(index) * step;
}

} // namespace TravelRoutePins
