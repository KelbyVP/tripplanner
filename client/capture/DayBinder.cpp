#include "capture/DayBinder.h"

#include "TimeDomain.h"

#include <QTime>
#include <QTimeZone>

#include <cmath>

namespace {

const BinderDay *dayOn(const TripWindow &trip, const QDate &date)
{
    for (const BinderDay &day : trip.days) {
        if (day.date == date)
            return &day;
    }
    return nullptr;
}

QDateTime intervalStart(const QDate &date, int offsetMin)
{
    return QDateTime(date, QTime(0, 0, 0), QTimeZone::UTC).addSecs(-qint64(offsetMin) * 60);
}

bool inWidened(const QDate &date, const TripWindow &trip)
{
    if (!trip.start.isValid() || !trip.end.isValid())
        return false;
    return date >= trip.start.addDays(-1) && date <= trip.end.addDays(1);
}

double dist2(const CaptureCoords &a, const CaptureCoords &b)
{
    const double dlat = a.lat - b.lat;
    const double dlon = a.lon - b.lon;
    return dlat * dlat + dlon * dlon;
}

void fillOccasionChips(BindResult *out, const QDateTime &utc, int offsetMin,
                       const TripWindow &trip, std::optional<CaptureCoords> fix)
{
    const QDateTime ship = utc.addSecs(qint64(offsetMin) * 60);
    const QDate day = out->dayDate.isEmpty()
        ? ship.date()
        : QDate::fromString(out->dayDate, Qt::ISODate);
    const int minutes = ship.time().hour() * 60 + ship.time().minute();
    QVector<BinderOccasion> inside;
    QVector<BinderOccasion> onDay;
    for (const BinderOccasion &occ : trip.occasions) {
        if (occ.day != day)
            continue;
        onDay.append(occ);
        const int start = TimeDomain::parseShipHhmm(occ.start);
        const int end = TimeDomain::parseShipHhmm(occ.end);
        if (start < 0 || end < 0)
            continue;
        if (minutes >= start && minutes < end)
            inside.append(occ);
    }
    if (inside.size() == 1) {
        out->occasionChips.append(inside.at(0).id);
        return;
    }
    if (inside.size() > 1) {
        for (const BinderOccasion &occ : inside)
            out->occasionChips.append(occ.id);
        return;
    }
    if (onDay.size() < 2)
        return;
    if (fix.has_value()) {
        int best = -1;
        double bestD = 0;
        for (int i = 0; i < onDay.size(); ++i) {
            if (!onDay.at(i).place.has_value())
                continue;
            const double d = dist2(*fix, *onDay.at(i).place);
            if (best < 0 || d < bestD) {
                best = i;
                bestD = d;
            }
        }
        if (best >= 0 && bestD < 1.0) {
            out->occasionChips.append(onDay.at(best).id);
            return;
        }
    }
    for (const BinderOccasion &occ : onDay)
        out->occasionChips.append(occ.id);
}

} // namespace

TripWindow tripWindowFrom(const QVector<DayRow> &days)
{
    TripWindow trip;
    if (days.isEmpty())
        return trip;
    trip.start = days.first().date;
    trip.end = days.last().date;
    trip.days.reserve(days.size() + 1);
    for (const DayRow &row : days) {
        BinderDay day;
        day.date = row.date;
        day.id = row.id;
        day.shipOffsetMin = row.segmentTimeOffsetMin;
        trip.days.append(day);
    }
    const QDate close = days.last().date.addDays(1);
    for (const BinderDay &day : trip.days) {
        if (day.date == close)
            return trip;
    }
    BinderDay closing;
    closing.date = close;
    closing.shipOffsetMin = days.last().segmentTimeOffsetMin;
    trip.days.append(closing);
    return trip;
}

BindResult bindDay(const QDateTime &utc, const TripWindow &trip,
                   std::optional<CaptureCoords> fix)
{
    BindResult out;
    if (!utc.isValid() || trip.days.isEmpty()) {
        out.needsDay = true;
        return out;
    }
    const QDateTime instant = utc.toUTC();
    const BinderDay *hit = nullptr;
    for (const BinderDay &day : trip.days) {
        if (!inWidened(day.date, trip))
            continue;
        if (!day.shipOffsetMin.has_value())
            continue;
        const BinderDay *next = dayOn(trip, day.date.addDays(1));
        if (!next || !next->shipOffsetMin.has_value())
            continue;
        const QDateTime start = intervalStart(day.date, *day.shipOffsetMin);
        const QDateTime end = intervalStart(day.date.addDays(1), *next->shipOffsetMin);
        if (instant >= start && instant < end) {
            hit = &day;
            break;
        }
    }
    if (hit) {
        out.inWindow = true;
        out.dayDate = hit->date.toString(Qt::ISODate);
        out.dayId = hit->id;
        out.shipOffsetMin = hit->shipOffsetMin;
        fillOccasionChips(&out, instant, *hit->shipOffsetMin, trip, fix);
        return out;
    }
    const QDate utcDate = instant.date();
    out.inWindow = inWidened(utcDate, trip);
    out.needsDay = out.inWindow;
    return out;
}

bool bindingsDiffer(const QDateTime &a, const QDateTime &b, const TripWindow &trip)
{
    const BindResult first = bindDay(a, trip);
    const BindResult second = bindDay(b, trip);
    return first.dayId != second.dayId || first.needsDay || second.needsDay;
}
