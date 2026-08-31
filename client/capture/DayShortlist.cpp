#include "capture/DayShortlist.h"

#include <QDateTime>
#include <QHash>
#include <QTimeZone>

#include <algorithm>
#include <cstdlib>

namespace {

const QString kProbably = QStringLiteral("Probably");
const QString kMaybe = QStringLiteral("Maybe");
const QString kCannot = QStringLiteral("Cannot tell");
const QString kUse7 = QStringLiteral("Use for the next 7 items");
const QString kMovedNight = QStringLiteral("The clock moved one hour that night.");
const QString kJumped = QStringLiteral("The clock jumped one hour.");
const QString kRestart = QStringLiteral("The phone restarted in between.");
const QString kNoZone = QStringLiteral("The photo has no time zone.");

QDateTime utcMs(qint64 ms)
{
    return QDateTime::fromMSecsSinceEpoch(ms, QTimeZone::UTC);
}

QStringList plainSpan(const QDate &a, const QDate &b, const TripWindow &trip)
{
    QDate lo = a <= b ? a : b;
    QDate hi = a <= b ? b : a;
    QStringList out;
    for (QDate d = lo; d.isValid() && d <= hi; d = d.addDays(1)) {
        for (const BinderDay &day : trip.days) {
            if (day.date == d)
                out.append(d.toString(Qt::ISODate));
        }
    }
    return out;
}

DayShortlist failClosed(const QString &reason, const QStringList &plain, bool anchors)
{
    DayShortlist o;
    o.confidenceWord = kCannot;
    o.reasonLine = reason;
    o.useForNext7 = kUse7;
    o.rung = QStringLiteral("R6");
    o.estimateMarker = true;
    o.plainDays = plain;
    o.anchorsRead = anchors;
    return o;
}

void sortChips(QVector<ShortlistChip> *chips)
{
    std::sort(chips->begin(), chips->end(), [](const ShortlistChip &a, const ShortlistChip &b) {
        if (a.weight != b.weight)
            return a.weight > b.weight;
        return a.dayDate < b.dayDate;
    });
}

void finishSurface(DayShortlist *o)
{
    o->useForNext7 = kUse7;
    o->confidenceWord = kCannot;
    if (o->chips.isEmpty())
        return;
    double rest = 0;
    for (int i = 1; i < o->chips.size(); ++i)
        rest += o->chips.at(i).weight;
    const bool leader = o->chips.size() == 1 || o->chips.at(0).weight > rest;
    o->confidenceWord = leader ? kProbably : kMaybe;
    o->preselected = leader;
}

struct Combo {
    QString dayDate;
    QString dayId;
};

QVector<ShortlistChip> collapse(QVector<Combo> combos)
{
    QVector<ShortlistChip> chips;
    if (combos.isEmpty())
        return chips;
    const double n = double(combos.size());
    QHash<QString, ShortlistChip> byDay;
    QHash<QString, double> weight;
    for (const Combo &c : combos) {
        weight[c.dayDate] += 1.0 / n;
        if (!byDay.contains(c.dayDate)) {
            ShortlistChip chip;
            chip.dayDate = c.dayDate;
            chip.dayId = c.dayId;
            byDay.insert(c.dayDate, chip);
        }
    }
    for (auto it = byDay.begin(); it != byDay.end(); ++it) {
        ShortlistChip chip = it.value();
        chip.weight = weight.value(chip.dayDate);
        chips.append(chip);
    }
    sortChips(&chips);
    return chips;
}

QVector<int> uniqueOffsets(const ClockAnchor &left, const ClockAnchor &right)
{
    QVector<int> out;
    auto add = [&](int v) {
        if (!out.contains(v))
            out.append(v);
    };
    add(left.tzOffsetMin);
    add(right.tzOffsetMin);
    if (left.shipOffsetMin.has_value())
        add(*left.shipOffsetMin);
    if (right.shipOffsetMin.has_value())
        add(*right.shipOffsetMin);
    return out;
}

QVector<qint64> uniqueSkews(const ClockAnchor &left, const ClockAnchor &right)
{
    // A jump is a step. Never average the two boot_walls.
    QVector<qint64> out;
    out.append(bootWallMs(left));
    const qint64 r = bootWallMs(right);
    if (r != out.first())
        out.append(r);
    return out;
}

BindResult mapUtc(qint64 ms, const TripWindow &trip)
{
    return bindDay(utcMs(ms), trip);
}

bool missingBoundary(const BindResult &b)
{
    return b.needsDay && b.dayDate.isEmpty();
}

DayShortlist fromChips(QVector<ShortlistChip> chips, const QString &rung, bool estimate,
                       bool anchors, const QString &reason, const QVector<int> &offsets)
{
    DayShortlist o;
    o.chips = chips;
    o.rung = rung;
    o.estimateMarker = estimate;
    o.anchorsRead = anchors;
    o.reasonLine = reason;
    o.candidateOffsetsMin = offsets;
    o.useForNext7 = kUse7;
    if (rung == QLatin1String("R3"))
        o.shipClockHour.clear();
    finishSurface(&o);
    return o;
}

std::optional<DayShortlist> libraryOrder(const ShortlistInput &in)
{
    if (!in.item.cameraWritten)
        return std::nullopt;
    QVector<NeighbourDay> same;
    for (const NeighbourDay &n : in.neighbours) {
        if (!n.placed || !n.cameraWritten)
            continue;
        if (n.deviceLocalId != in.item.deviceLocalId)
            continue;
        same.append(n);
    }
    std::sort(same.begin(), same.end(), [](const NeighbourDay &a, const NeighbourDay &b) {
        return a.generationAdded < b.generationAdded;
    });
    NeighbourDay left;
    NeighbourDay right;
    bool hasL = false;
    bool hasR = false;
    for (const NeighbourDay &n : same) {
        if (n.generationAdded < in.item.generationAdded) {
            left = n;
            hasL = true;
        } else if (n.generationAdded > in.item.generationAdded && !hasR) {
            right = n;
            hasR = true;
        }
    }
    if (!hasL || !hasR)
        return std::nullopt;
    DayShortlist o;
    o.anchorsRead = false;
    o.estimateMarker = false;
    o.useForNext7 = kUse7;
    ShortlistChip a;
    a.dayDate = left.dayDate;
    a.dayId = left.dayId;
    a.weight = 1;
    if (left.dayDate == right.dayDate) {
        o.chips.append(a);
        o.confidenceWord = kProbably;
        o.preselected = true;
        o.rung = QStringLiteral("R0");
        finishSurface(&o);
        return o;
    }
    ShortlistChip b;
    b.dayDate = right.dayDate;
    b.dayId = right.dayId;
    b.weight = 1;
    if (a.dayDate > b.dayDate)
        std::swap(a, b);
    a.weight = 0.5;
    b.weight = 0.5;
    o.chips.append(a);
    o.chips.append(b);
    o.confidenceWord = kMaybe;
    o.rung = QStringLiteral("R4");
    finishSurface(&o);
    return o;
}

std::optional<DayShortlist> gpsSession(const ShortlistInput &in)
{
    qint64 gps = 0;
    bool found = false;
    for (const NeedsDayItem &it : in.sessionItems) {
        if (!it.hasGps)
            continue;
        gps = it.gpsUtcMs != 0 ? it.gpsUtcMs : it.utcMs.value_or(it.wallMs);
        found = true;
        break;
    }
    if (!found)
        return std::nullopt;
    const qint64 inst = in.item.utcMs.value_or(gps);
    const BindResult b = mapUtc(inst, in.trip);
    if (missingBoundary(b))
        return failClosed(kNoZone, {}, true);
    if (b.dayDate.isEmpty())
        return std::nullopt;
    ShortlistChip chip;
    chip.dayDate = b.dayDate;
    chip.dayId = b.dayId;
    chip.weight = 1;
    return fromChips({chip}, QStringLiteral("R1"), true, true, {}, {});
}

} // namespace

QSet<QDate> escapeScheduledJumpNights()
{
    // Corroboration only. Never a source of candidate offsets.
    return {
        QDate(2026, 9, 27),
        QDate(2026, 10, 1),
        QDate(2026, 10, 2),
        QDate(2026, 10, 3),
        QDate(2026, 10, 5),
        QDate(2026, 10, 7),
    };
}

DayShortlist rankNeedsDay(const ShortlistInput &in)
{
    if (const auto lib = libraryOrder(in))
        return *lib;
    if (const auto gps = gpsSession(in))
        return *gps;

    if (in.item.selfDating && in.item.utcMs.has_value()) {
        const BindResult b = mapUtc(*in.item.utcMs, in.trip);
        if (missingBoundary(b))
            return failClosed(kNoZone, {}, false);
        if (!b.dayDate.isEmpty() && !b.needsDay) {
            ShortlistChip chip;
            chip.dayDate = b.dayDate;
            chip.dayId = b.dayId;
            chip.weight = 1;
            DayShortlist o = fromChips({chip}, QStringLiteral("R0"), false, false, {}, {});
            o.estimateMarker = false;
            o.anchorsRead = false;
            return o;
        }
        return failClosed(kNoZone, {}, false);
    }

    const qint64 instant = in.item.utcMs.value_or(in.item.wallMs);
    int li = -1;
    int ri = -1;
    qint64 bestL = 0;
    qint64 bestR = 0;
    for (int i = 0; i < in.anchors.size(); ++i) {
        const qint64 w = in.anchors.at(i).wallMs;
        if (w <= instant && (li < 0 || w > bestL)) {
            li = i;
            bestL = w;
        }
        if (w >= instant && (ri < 0 || w < bestR)) {
            ri = i;
            bestR = w;
        }
    }
    if (li < 0)
        li = ri;
    if (ri < 0)
        ri = li;
    if (li < 0)
        return failClosed(kNoZone, {}, false);

    const ClockAnchor left = in.anchors.at(li);
    const ClockAnchor right = in.anchors.at(ri);
    const QVector<int> offsets = uniqueOffsets(left, right);
    const QDate d0 = utcMs(left.wallMs).date();
    const QDate d1 = utcMs(right.wallMs).date();
    const QStringList spanDays = plainSpan(d0, d1, in.trip);
    const int span = std::abs(d0.daysTo(d1));
    const bool oneBoot = left.bootId == right.bootId;
    if (!oneBoot) {
        DayShortlist o = failClosed(kRestart, spanDays, true);
        o.candidateOffsetsMin = offsets;
        return o;
    }
    if (span > 3 || spanDays.size() > 3) {
        DayShortlist o = failClosed(kNoZone, spanDays, true);
        o.candidateOffsetsMin = offsets;
        return o;
    }

    const QVector<qint64> skews = uniqueSkews(left, right);
    const bool jumped = skews.size() > 1;
    const qint64 jump = jumped ? (skews.at(1) - skews.at(0)) : 0;
    const qint64 refSkew = skews.at(0);
    const int refTz = offsets.at(0);
    const bool jumpOn = in.jumpRungsOverride.value_or(clockJumpRungsAvailable());
    const bool trusted = left.trustedSource == QLatin1String("gnss")
        || left.trustedSource == QLatin1String("network_time")
        || left.trustedSource == QLatin1String("user_confirmed")
        || right.trustedSource == QLatin1String("gnss")
        || right.trustedSource == QLatin1String("network_time")
        || right.trustedSource == QLatin1String("user_confirmed");

    QVector<Combo> combos;
    for (qint64 skew : skews) {
        for (int tz : offsets) {
            const qint64 utc = instant - (skew - refSkew) - qint64(tz - refTz) * 60000;
            const BindResult b = mapUtc(utc, in.trip);
            if (missingBoundary(b))
                return failClosed(kNoZone, spanDays, true);
            if (b.dayDate.isEmpty() || b.needsDay)
                continue;
            Combo c;
            c.dayDate = b.dayDate;
            c.dayId = b.dayId;
            combos.append(c);
        }
    }

    QVector<ShortlistChip> chips = collapse(combos);
    if (!in.confirmedDay.isEmpty()) {
        for (ShortlistChip &c : chips) {
            if (c.dayDate == in.confirmedDay)
                c.weight += 10;
        }
        sortChips(&chips);
    }
    if (chips.size() > 3)
        chips = chips.mid(0, 3);

    QSet<QDate> nights = in.scheduledJumpNights;
    QString reason = kNoZone;
    if (jumped && std::llabs(jump) == 3'600'000) {
        const QDate night = utcMs(std::max(left.wallMs, right.wallMs)).date();
        const bool scheduled = nights.contains(night);
        reason = scheduled ? kMovedNight : kJumped;
        if (scheduled && !chips.isEmpty())
            chips[0].weight += 0.05;
        sortChips(&chips);
    }

    auto emitRung = [&](const QString &rung) {
        return fromChips(chips, rung, true, true, reason, offsets);
    };

    if (jumpOn && !jumped && trusted && !chips.isEmpty())
        return emitRung(QStringLiteral("R1"));
    if (jumpOn && !jumped && !chips.isEmpty())
        return emitRung(QStringLiteral("R2"));

    QSet<QString> days;
    for (const ShortlistChip &c : chips)
        days.insert(c.dayDate);
    if (days.size() == 1) {
        DayShortlist o = emitRung(QStringLiteral("R3"));
        o.shipClockHour.clear();
        return o;
    }
    if (jumpOn && jumped && !chips.isEmpty())
        return emitRung(QStringLiteral("R5"));
    if (!chips.isEmpty())
        return emitRung(QStringLiteral("R4"));
    return failClosed(reason, spanDays, true);
}
