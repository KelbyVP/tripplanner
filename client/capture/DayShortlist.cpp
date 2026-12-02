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
const QString kWideSpan = QStringLiteral("The clock span is too wide.");
const QString kMissingOffset = QStringLiteral("The next day's offset is missing.");
const QString kEmptyLedger = QStringLiteral("The clock ledger is empty.");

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

void finishSurface(DayShortlist *o, bool jumpSplit)
{
    o->useForNext7 = kUse7;
    o->confidenceWord = kCannot;
    double rest = 0;
    for (int i = 1; i < o->chips.size(); ++i)
        rest += o->chips.at(i).weight;
    const bool leader = o->chips.size() == 1 || o->chips.at(0).weight > rest;
    // A two-sided jump must not preselect: corroboration never names when
    // inside the bracket the step happened.
    if (jumpSplit && o->chips.size() >= 2) {
        o->confidenceWord = kMaybe;
        o->preselected = false;
        return;
    }
    o->confidenceWord = leader ? kProbably : kMaybe;
    o->preselected = leader;
}

// Reader only, and the one place in the app that may still name `gnss`. W5 was
// struck on 2026-09-06, so nothing writes that value any more; rows an earlier
// build already appended to clocks[] carry it, and demoting them to untrusted
// on read would rewrite history the ledger actually recorded. The ranking also
// still has to order `network_time` and `user_confirmed` against `none`.
// tst_clock_anchor::noCapturePathCanSetGnssTrust cites this file by path and
// fails if the literal leaves it, or if any producer names it again.
int trustRank(const QString &src)
{
    if (src == QLatin1String("gnss"))
        return 0;
    if (src == QLatin1String("network_time"))
        return 1;
    if (src == QLatin1String("user_confirmed"))
        return 2;
    return 3;
}

struct Combo {
    QString dayDate;
    QString dayId;
    double spanShare{1};
    qint64 uncertainty{0};
    int trust{3};
};

QVector<ShortlistChip> collapse(QVector<Combo> combos)
{
    QVector<ShortlistChip> chips;
    if (combos.isEmpty())
        return chips;
    QHash<QString, ShortlistChip> byDay;
    QHash<QString, double> weight;
    QHash<QString, qint64> unc;
    QHash<QString, int> trust;
    for (const Combo &c : combos) {
        weight[c.dayDate] += c.spanShare;
        if (!byDay.contains(c.dayDate) || c.uncertainty < unc.value(c.dayDate)
            || (c.uncertainty == unc.value(c.dayDate) && c.trust < trust.value(c.dayDate))) {
            ShortlistChip chip;
            chip.dayDate = c.dayDate;
            chip.dayId = c.dayId;
            byDay.insert(c.dayDate, chip);
            unc.insert(c.dayDate, c.uncertainty);
            trust.insert(c.dayDate, c.trust);
        }
    }
    for (auto it = byDay.begin(); it != byDay.end(); ++it) {
        ShortlistChip chip = it.value();
        chip.weight = weight.value(chip.dayDate);
        chips.append(chip);
    }
    std::sort(chips.begin(), chips.end(), [&](const ShortlistChip &a, const ShortlistChip &b) {
        if (a.weight != b.weight)
            return a.weight > b.weight;
        const qint64 ua = unc.value(a.dayDate);
        const qint64 ub = unc.value(b.dayDate);
        if (ua != ub)
            return ua < ub;
        const int ta = trust.value(a.dayDate);
        const int tb = trust.value(b.dayDate);
        if (ta != tb)
            return ta < tb;
        return a.dayDate < b.dayDate;
    });
    return chips;
}

QVector<int> uniqueTzOffsets(const ClockAnchor &left, const ClockAnchor &right)
{
    QVector<int> out;
    auto add = [&](int v) {
        if (!out.contains(v))
            out.append(v);
    };
    add(left.tzOffsetMin);
    add(right.tzOffsetMin);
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
                       bool anchors, const QString &reason, const QVector<int> &offsets,
                       bool jumpSplit = false)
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
    finishSurface(&o, jumpSplit);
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
        if (n.directory != in.item.directory)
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
        o.rung = QStringLiteral("5a");
        finishSurface(&o, false);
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
    o.rung = QStringLiteral("5a");
    finishSurface(&o, false);
    return o;
}

std::optional<DayShortlist> gpsSession(const ShortlistInput &in)
{
    qint64 gpsUtc = 0;
    qint64 gpsWall = 0;
    bool found = false;
    for (const NeedsDayItem &it : in.sessionItems) {
        if (!it.hasGps)
            continue;
        gpsUtc = it.gpsUtcMs != 0 ? it.gpsUtcMs : it.utcMs.value_or(it.wallMs);
        gpsWall = it.wallMs != 0 ? it.wallMs : it.utcMs.value_or(gpsUtc);
        found = true;
        break;
    }
    if (!found)
        return std::nullopt;
    const qint64 skew = gpsWall - gpsUtc;
    const qint64 inst = in.item.wallMs - skew;
    const BindResult b = mapUtc(inst, in.trip);
    if (missingBoundary(b))
        return failClosed(kMissingOffset, {}, true);
    if (b.dayDate.isEmpty())
        return std::nullopt;
    ShortlistChip chip;
    chip.dayDate = b.dayDate;
    chip.dayId = b.dayId;
    chip.weight = 1;
    return fromChips({chip}, QStringLiteral("5b"), true, true, {}, {});
}

} // namespace

qint64 gpsSessionWallMs(qint64 gpsUtcMs, qint64 dateTakenMs, qint64 altMs, bool hasAlt)
{
    if (hasAlt && altMs != gpsUtcMs)
        return altMs;
    if (dateTakenMs > 0 && dateTakenMs != gpsUtcMs)
        return dateTakenMs;
    return gpsUtcMs;
}

QSet<QDate> scheduledJumpNights(const TripWindow &trip)
{
    QSet<QDate> out;
    QVector<BinderDay> days = trip.days;
    std::sort(days.begin(), days.end(),
              [](const BinderDay &a, const BinderDay &b) { return a.date < b.date; });
    for (int i = 1; i < days.size(); ++i) {
        if (!days[i - 1].shipOffsetMin.has_value() || !days[i].shipOffsetMin.has_value())
            continue;
        if (*days[i - 1].shipOffsetMin != *days[i].shipOffsetMin)
            out.insert(days[i].date);
    }
    return out;
}

DayShortlist ledgerRung(const ShortlistInput &in)
{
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
    const bool bothSides = li >= 0 && ri >= 0;
    if (li < 0)
        li = ri;
    if (ri < 0)
        ri = li;
    if (li < 0)
        return failClosed(kEmptyLedger, {}, false);

    const ClockAnchor left = in.anchors.at(li);
    const ClockAnchor right = in.anchors.at(ri);
    const QVector<int> offsets = uniqueTzOffsets(left, right);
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
        DayShortlist o = failClosed(kWideSpan, spanDays, true);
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
    const double share = 1.0 / double(skews.size());
    for (qint64 skew : skews) {
        const ClockAnchor &src = (skew == bootWallMs(left)) ? left : right;
        for (int tz : offsets) {
            const qint64 utc = instant - (skew - refSkew) - qint64(tz - refTz) * 60000;
            const BindResult b = mapUtc(utc, in.trip);
            if (missingBoundary(b))
                return failClosed(kMissingOffset, spanDays, true);
            if (b.dayDate.isEmpty() || b.needsDay)
                continue;
            Combo c;
            c.dayDate = b.dayDate;
            c.dayId = b.dayId;
            c.spanShare = share / double(offsets.size());
            c.uncertainty = src.uncertaintyMs;
            c.trust = trustRank(src.trustedSource);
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
    if (chips.size() > 3) {
        DayShortlist o = failClosed(kWideSpan, spanDays, true);
        o.candidateOffsetsMin = offsets;
        return o;
    }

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
        return fromChips(chips, rung, true, true, reason, offsets,
                         jumped && in.confirmedDay.isEmpty());
    };

    if (jumpOn && bothSides && !jumped && trusted && !chips.isEmpty())
        return emitRung(QStringLiteral("R1"));
    if (jumpOn && bothSides && !jumped && !chips.isEmpty())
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

DayShortlist rankNeedsDay(const ShortlistInput &in)
{
    if (in.item.selfDating && in.item.utcMs.has_value()) {
        const BindResult b = mapUtc(*in.item.utcMs, in.trip);
        if (missingBoundary(b))
            return failClosed(kMissingOffset, {}, false);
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

    if (const auto lib = libraryOrder(in))
        return *lib;
    if (const auto gps = gpsSession(in))
        return *gps;

    return ledgerRung(in);
}
