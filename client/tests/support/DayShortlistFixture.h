#pragma once

#include "capture/DayShortlist.h"
#include "support/RepoBytes.h"

#include <QDate>
#include <QString>
#include <QVector>

namespace tptest {

inline TripWindow escapeTrip(bool withOct13 = true)
{
    TripWindow trip;
    trip.start = QDate(2026, 9, 26);
    trip.end = QDate(2026, 10, 12);
    const struct {
        int y;
        int m;
        int d;
        int off;
    } rows[] = {
        {2026, 9, 25, -240},  {2026, 9, 26, -240}, {2026, 9, 27, -180},
        {2026, 9, 28, -180},  {2026, 9, 29, -180}, {2026, 9, 30, -180},
        {2026, 10, 1, -120},  {2026, 10, 2, -60},  {2026, 10, 3, 0},
        {2026, 10, 4, 0},     {2026, 10, 5, 60},   {2026, 10, 6, 60},
        {2026, 10, 7, 120},   {2026, 10, 8, 120},  {2026, 10, 9, 120},
        {2026, 10, 10, 120},  {2026, 10, 11, 120}, {2026, 10, 12, 120},
        {2026, 10, 13, 120},  {2026, 10, 14, 120},
    };
    for (const auto &r : rows) {
        const QDate d(r.y, r.m, r.d);
        if (!withOct13 && (d == QDate(2026, 10, 13) || d == QDate(2026, 10, 14)))
            continue;
        BinderDay day;
        day.date = d;
        day.id = QStringLiteral("day_") + d.toString(Qt::ISODate);
        day.shipOffsetMin = r.off;
        trip.days.append(day);
    }
    return trip;
}

inline ClockAnchor anc(qint64 mono, qint64 wall, int tz, int ship,
                       const QString &boot = QStringLiteral("boot-a"),
                       const QString &trust = QStringLiteral("none"),
                       qint64 unc = 0, qint64 trusted = 0)
{
    ClockAnchor a;
    a.bootId = boot;
    a.monoMs = mono;
    a.wallMs = wall;
    a.tzOffsetMin = tz;
    a.shipOffsetMin = ship;
    a.trustedSource = trust;
    a.uncertaintyMs = unc;
    a.trustedMs = trusted;
    return a;
}

inline NeedsDayItem itemAt(qint64 wallMs, bool selfDating = false)
{
    NeedsDayItem item;
    item.id = QStringLiteral("need-1");
    item.wallMs = wallMs;
    item.utcMs = wallMs;
    item.selfDating = selfDating;
    item.deviceLocalId = QStringLiteral("dev-a");
    item.cameraWritten = true;
    item.generationAdded = 50;
    return item;
}

inline DayShortlist rank(const NeedsDayItem &item, const QVector<ClockAnchor> &anchors,
                         bool jumpOn = true, const TripWindow &trip = escapeTrip())
{
    ShortlistInput in;
    in.item = item;
    in.anchors = anchors;
    in.trip = trip;
    in.jumpRungsOverride = jumpOn;
    in.scheduledJumpNights = scheduledJumpNights(trip);
    return rankNeedsDay(in);
}

} // namespace tptest
