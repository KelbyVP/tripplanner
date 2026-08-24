#include "TimeDomain.h"

#include <QLatin1Char>

namespace TimeDomain {

int parseShipHhmm(QStringView hhmm)
{
    // Strict on purpose. Brief 05 K12 makes an unpadded "9:00" invalid on the
    // server, so rescuing it here would hand the client a clock the server
    // refuses. No trim either: a caller that wants tolerance trims first, and
    // that decision stays visible at the call site.
    if (hhmm.size() != 5 || hhmm.at(2) != QLatin1Char(':'))
        return -1;
    for (const int at : {0, 1, 3, 4}) {
        const QChar digit = hhmm.at(at);
        if (digit < QLatin1Char('0') || digit > QLatin1Char('9'))
            return -1;
    }
    const int hours = hhmm.left(2).toInt();
    const int minutes = hhmm.mid(3, 2).toInt();
    if (hours > 23 || minutes > 59)
        return -1;
    return hours * 60 + minutes;
}

QString formatShip12(int minutes)
{
    // Outside the day is not a clock. Returning empty keeps a bad value
    // invisible rather than painting it as a plausible time.
    if (minutes < 0 || minutes > 1439)
        return {};
    const int hours = minutes / 60;
    const int past = minutes % 60;
    // 00 and 12 both read as 12; the rest is the usual twelve-hour wrap.
    const int shown = ((hours + 11) % 12) + 1;
    return QStringLiteral("%1:%2").arg(shown).arg(past, 2, 10, QLatin1Char('0'));
}

} // namespace TimeDomain
