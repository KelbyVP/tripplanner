#include "DayBinder.h"

#include <QTimeZone>
#include <QtMath>

namespace {

QDate parseDate(const QString &text)
{
    return QDate::fromString(text, QStringLiteral("yyyy-MM-dd"));
}

DayOffset findNext(const QVector<DayOffset> &days, const QDate &date)
{
    const QDate next = date.addDays(1);
    for (const DayOffset &d : days) {
        if (parseDate(d.date) == next)
            return d;
    }
    return {};
}

int shipMinutes(const QDateTime &utc, int offsetMin)
{
    const QDateTime ship = utc.toUTC().addSecs(qint64(offsetMin) * 60);
    return ship.time().hour() * 60 + ship.time().minute();
}

double placeDist2(double lat1, double lon1, double lat2, double lon2)
{
    const double dlat = lat1 - lat2;
    const double dlon = lon1 - lon2;
    return dlat * dlat + dlon * dlon;
}

} // namespace

QDateTime dayStartUtc(const DayOffset &day)
{
    const QDate d = parseDate(day.date);
    if (!d.isValid() || !day.hasOffset)
        return {};
    return QDateTime(d, QTime(0, 0), QTimeZone::UTC).addSecs(-qint64(day.offsetMin) * 60);
}

QDateTime dayEndUtc(const DayOffset &day, const DayOffset &next)
{
    Q_UNUSED(day);
    const QDate n = parseDate(next.date);
    if (!n.isValid() || !next.hasOffset)
        return {};
    return QDateTime(n, QTime(0, 0), QTimeZone::UTC).addSecs(-qint64(next.offsetMin) * 60);
}

BindResult bindDay(const BindInput &in)
{
    BindResult out;
    if (!in.utc.isValid()) {
        out.needsDay = true;
        out.label = QStringLiteral("Needs a day");
        return out;
    }
    const QDateTime utc = in.utc.toUTC();
    for (const DayOffset &day : in.days) {
        if (!day.hasOffset)
            continue;
        const DayOffset next = findNext(in.days, parseDate(day.date));
        if (!next.hasOffset || next.date.isEmpty())
            continue;
        const QDateTime start = dayStartUtc(day);
        const QDateTime end = dayEndUtc(day, next);
        if (!start.isValid() || !end.isValid())
            continue;
        if (utc >= start && utc < end) {
            out.dayDate = day.date;
            out.dayId = day.dayId;
            out.offsetMin = day.offsetMin;
            const int t = shipMinutes(utc, day.offsetMin);
            QVector<OccasionWindow> hit;
            QVector<OccasionWindow> ordered = in.occasions;
            for (const OccasionWindow &w : ordered) {
                if (t >= w.startMin && t < w.endMin)
                    hit.append(w);
            }
            if (hit.size() == 1) {
                out.occasionChips.append(hit.at(0).chip);
            } else if (hit.isEmpty() && ordered.size() >= 2) {
                OccasionWindow before;
                OccasionWindow after;
                bool hasBefore = false;
                bool hasAfter = false;
                for (const OccasionWindow &w : ordered) {
                    if (w.endMin <= t && (!hasBefore || w.endMin > before.endMin)) {
                        before = w;
                        hasBefore = true;
                    }
                    if (w.startMin > t && (!hasAfter || w.startMin < after.startMin)) {
                        after = w;
                        hasAfter = true;
                    }
                }
                if (hasBefore && hasAfter) {
                    if (in.hasFix) {
                        OccasionWindow pick;
                        bool picked = false;
                        const double near = 0.05 * 0.05;
                        if (before.hasPlace
                            && placeDist2(in.lat, in.lon, before.lat, before.lon) < near) {
                            pick = before;
                            picked = true;
                        } else if (after.hasPlace
                                   && placeDist2(in.lat, in.lon, after.lat, after.lon) < near) {
                            pick = after;
                            picked = true;
                        }
                        if (picked)
                            out.occasionChips.append(pick.chip);
                        else {
                            out.occasionChips.append(before.chip);
                            out.occasionChips.append(after.chip);
                        }
                    } else {
                        out.occasionChips.append(before.chip);
                        out.occasionChips.append(after.chip);
                    }
                }
            }
            return out;
        }
    }
    out.needsDay = true;
    out.label = QStringLiteral("Needs a day");
    return out;
}

bool inWidenedWindow(const QDateTime &utc, const TripWindow &window)
{
    if (!utc.isValid())
        return false;
    const QDate d = utc.toUTC().date();
    return d >= window.first.addDays(-1) && d <= window.last.addDays(1);
}
