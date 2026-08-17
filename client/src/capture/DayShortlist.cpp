#include "DayShortlist.h"

#include <QDateTime>
#include <QMap>
#include <QSet>
#include <QTimeZone>
#include <algorithm>
#include <optional>

namespace {

int trustRank(const QString &src)
{
    if (src == QLatin1String("gnss"))
        return 3;
    if (src == QLatin1String("network_time"))
        return 2;
    if (src == QLatin1String("user_confirmed"))
        return 1;
    return 0;
}

bool hasExplicitOffset(const QString &text)
{
    return text.contains(QLatin1Char('Z'), Qt::CaseInsensitive)
        || text.contains(QLatin1Char('+'))
        || text.lastIndexOf(QLatin1Char('-')) > 7;
}

BindResult bindUtc(qint64 utcMs, const QVector<DayOffset> &days)
{
    BindInput in;
    in.utc = QDateTime::fromMSecsSinceEpoch(utcMs, QTimeZone::UTC);
    in.days = days;
    return bindDay(in);
}

bool trustedEnd(const BracketEnd &end)
{
    return end.present && end.anchor.trustedSource != QLatin1String("none")
        && !end.anchor.trustedSource.isEmpty();
}

QString endSource(const Bracket &br)
{
    const int left = trustedEnd(br.left) ? trustRank(br.left.anchor.trustedSource) : -1;
    const int right = trustedEnd(br.right) ? trustRank(br.right.anchor.trustedSource) : -1;
    if (left >= right && left >= 0)
        return br.left.anchor.trustedSource;
    if (right >= 0)
        return br.right.anchor.trustedSource;
    return QStringLiteral("none");
}

qint64 endUncertainty(const Bracket &br)
{
    qint64 u = br.left.anchor.uncertaintyMs;
    if (br.right.present)
        u = qMin(u, br.right.anchor.uncertaintyMs);
    return u;
}

void sortWeighted(QVector<WeightedDay> *days)
{
    std::sort(days->begin(), days->end(), [](const WeightedDay &a, const WeightedDay &b) {
        if (a.share != b.share)
            return a.share > b.share;
        if (a.uncertaintyMs != b.uncertaintyMs)
            return a.uncertaintyMs < b.uncertaintyMs;
        const int ta = trustRank(a.trustedSource);
        const int tb = trustRank(b.trustedSource);
        if (ta != tb)
            return ta > tb;
        return a.dayDate < b.dayDate;
    });
}

int daySpan(const QVector<WeightedDay> &days)
{
    if (days.isEmpty())
        return 0;
    QDate lo;
    QDate hi;
    for (const WeightedDay &d : days) {
        const QDate cur = QDate::fromString(d.dayDate, QStringLiteral("yyyy-MM-dd"));
        if (!cur.isValid())
            continue;
        if (!lo.isValid() || cur < lo)
            lo = cur;
        if (!hi.isValid() || cur > hi)
            hi = cur;
    }
    if (!lo.isValid())
        return days.size();
    return lo.daysTo(hi) + 1;
}

ShortlistResult failClosed(const QVector<DayOffset> &days, const QString &reason = {})
{
    ShortlistResult r;
    r.word = QStringLiteral("Cannot tell");
    r.rung = QStringLiteral("R6");
    r.estimateMarker = true;
    r.reason = reason;
    for (const DayOffset &d : days) {
        if (!d.date.isEmpty())
            r.plainDays.append(d.date);
    }
    return r;
}

void addMapped(QMap<QString, WeightedDay> *byDay, const BindResult &b, double share,
               qint64 unc, const QString &src)
{
    if (b.needsDay || b.dayDate.isEmpty())
        return;
    WeightedDay &slot = (*byDay)[b.dayDate];
    if (slot.dayDate.isEmpty()) {
        slot.dayDate = b.dayDate;
        slot.dayId = b.dayId;
        slot.uncertaintyMs = unc;
        slot.trustedSource = src;
    } else {
        slot.uncertaintyMs = qMin(slot.uncertaintyMs, unc);
        if (trustRank(src) > trustRank(slot.trustedSource))
            slot.trustedSource = src;
    }
    slot.share += share;
}

QVector<WeightedDay> sortedDays(const QMap<QString, WeightedDay> &byDay)
{
    QVector<WeightedDay> out;
    for (auto it = byDay.begin(); it != byDay.end(); ++it)
        out.append(it.value());
    sortWeighted(&out);
    return out;
}

bool nearMidnight(qint64 utcMs)
{
    const QTime t = QDateTime::fromMSecsSinceEpoch(utcMs, QTimeZone::UTC).time();
    return t.hour() < 6 || t.hour() >= 18;
}

ShortlistResult fromDays(const QString &rung, const QVector<WeightedDay> &days,
                         bool estimate, int reads, bool sameBoot, const QString &reason,
                         const QVector<DayOffset> &allDays)
{
    if (days.isEmpty() || daySpan(days) > 3) {
        ShortlistResult r = failClosed(allDays, reason);
        r.anchorReads = reads;
        return r;
    }
    ShortlistResult r;
    r.rung = rung;
    r.estimateMarker = estimate;
    r.anchorReads = reads;
    r.reason = reason;
    r.useForNext = QStringLiteral("Use for the next 7 items");
    double top = days.first().share;
    double rest = 0;
    for (int i = 1; i < days.size(); ++i)
        rest += days.at(i).share;
    const bool leader = days.size() == 1 || top > rest;
    if (sameBoot && leader)
        r.word = QStringLiteral("Probably");
    else if (sameBoot && days.size() <= 3)
        r.word = QStringLiteral("Maybe");
    else {
        r = failClosed(allDays, reason);
        r.anchorReads = reads;
        return r;
    }
    r.preselect = sameBoot && leader;
    for (const WeightedDay &d : days) {
        ShortlistCandidate c;
        c.dayDate = d.dayDate;
        c.dayId = d.dayId;
        c.weight = d.share;
        c.uncertaintyMs = d.uncertaintyMs;
        c.trustedSource = d.trustedSource;
        r.chips.append(c);
    }
    return r;
}

bool eligibleNeighbour(const NeighbourBound &n, const ShortlistItem &item)
{
    if (!n.placed || !n.cameraWritten || !item.cameraWritten)
        return false;
    if (n.generationAdded <= 0 || item.generationAdded <= 0)
        return false;
    if (n.deviceId != item.deviceId)
        return false;
#ifdef Q_OS_WIN
    if (n.folderRoot != item.folderRoot)
        return false;
#else
    Q_UNUSED(item);
#endif
    return true;
}

std::optional<ShortlistResult> neighbourBound(const ShortlistInput &in)
{
    QVector<NeighbourBound> rows;
    for (const NeighbourBound &n : in.neighbours) {
        if (eligibleNeighbour(n, in.item))
            rows.append(n);
    }
    if (rows.isEmpty())
        return std::nullopt;
    std::sort(rows.begin(), rows.end(), [](const NeighbourBound &a, const NeighbourBound &b) {
        return a.generationAdded < b.generationAdded;
    });
    const NeighbourBound *left = nullptr;
    const NeighbourBound *right = nullptr;
    for (const NeighbourBound &n : rows) {
        if (n.generationAdded < in.item.generationAdded)
            left = &n;
        else if (n.generationAdded > in.item.generationAdded && !right)
            right = &n;
    }
    if (!left || !right)
        return std::nullopt;
    QVector<WeightedDay> days;
    WeightedDay a;
    a.dayDate = left->dayDate;
    a.dayId = left->dayId;
    a.share = 0.5;
    days.append(a);
    if (right->dayDate != left->dayDate) {
        WeightedDay b;
        b.dayDate = right->dayDate;
        b.dayId = right->dayId;
        b.share = 0.5;
        days.append(b);
    } else {
        days[0].share = 1.0;
    }
    return fromDays(QStringLiteral("5a"), days, true, 0, true, {}, in.days);
}

std::optional<ShortlistResult> gpsSettle(const ShortlistInput &in)
{
    if (in.gpsPhotos.isEmpty() || in.item.itemWallMs == 0)
        return std::nullopt;
    QSet<QString> boots;
    for (const ClockAnchor &a : in.anchors)
        boots.insert(a.bootId);
    for (const GpsPhoto &g : in.gpsPhotos) {
        if (!boots.isEmpty() && !boots.contains(g.bootId) && !in.anchors.isEmpty())
            continue;
        const qint64 utc = in.item.itemWallMs - (g.wallMs - g.gpsUtcMs);
        const BindResult b = bindUtc(utc, in.days);
        if (b.needsDay || b.dayDate.isEmpty())
            continue;
        WeightedDay d;
        d.dayDate = b.dayDate;
        d.dayId = b.dayId;
        d.share = 1.0;
        d.trustedSource = QStringLiteral("gnss");
        return fromDays(QStringLiteral("5b"), {d}, true, 0, true, {}, in.days);
    }
    return std::nullopt;
}

QVector<int> candidateTzs(const Bracket &br)
{
    QVector<int> tzs;
    auto add = [&](const BracketEnd &end) {
        if (!end.present)
            return;
        if (!tzs.contains(end.anchor.tzOffsetMin))
            tzs.append(end.anchor.tzOffsetMin);
        if (end.anchor.hasShipOffset && !tzs.contains(end.anchor.shipOffsetMin))
            tzs.append(end.anchor.shipOffsetMin);
    };
    add(br.left);
    add(br.right);
    return tzs;
}

QVector<qint64> candidateSkews(const Bracket &br)
{
    QVector<qint64> skews;
    if (br.left.present)
        skews.append(bootWall(br.left.anchor));
    if (br.right.present) {
        const qint64 s = bootWall(br.right.anchor);
        if (!skews.contains(s))
            skews.append(s);
    }
    return skews;
}

// Clock-face numbers stay. The candidate zone names the offset.
QDateTime instantFromPair(qint64 itemWallMs, qint64 skew, qint64 leftSkew, int tzMin)
{
    const qint64 wallInSkew = itemWallMs - (skew - leftSkew);
    const QDateTime face = QDateTime::fromMSecsSinceEpoch(wallInSkew, QTimeZone::UTC);
    return QDateTime(face.date(), face.time(),
                     QTimeZone::fromSecondsAheadOfUtc(tzMin * 60))
        .toUTC();
}

QMap<QString, WeightedDay> mapPairs(const Bracket &br, qint64 itemWallMs,
                                    const QVector<DayOffset> &days,
                                    const QVector<Confirmation> &pins)
{
    QMap<QString, WeightedDay> byDay;
    if (!br.ok)
        return byDay;
    const QVector<int> tzs = candidateTzs(br);
    const QVector<qint64> skews = candidateSkews(br);
    const qint64 leftSkew = bootWall(br.left.anchor);
    qint64 preferredSkew = 0;
    bool havePinSkew = false;
    for (const Confirmation &pin : pins) {
        if (pin.pinnedBootWall == 0)
            continue;
        if (!pin.bootId.isEmpty() && pin.bootId != br.left.anchor.bootId)
            continue;
        preferredSkew = pin.pinnedBootWall;
        havePinSkew = true;
    }
    const int n = qMax(1, skews.size() * tzs.size());
    const double base = 1.0 / n;
    for (qint64 skew : skews) {
        const QString src = (br.right.present && bootWall(br.right.anchor) == skew)
            ? br.right.anchor.trustedSource
            : br.left.anchor.trustedSource;
        for (int tz : tzs) {
            double share = base;
            if (havePinSkew && skew == preferredSkew)
                share *= 2.0;
            const QDateTime utc = instantFromPair(itemWallMs, skew, leftSkew, tz);
            addMapped(&byDay, bindUtc(utc.toMSecsSinceEpoch(), days), share,
                      endUncertainty(br), src);
        }
    }
    for (const Confirmation &pin : pins) {
        if (pin.dayDate.isEmpty())
            continue;
        if (br.sameBoot && !pin.bootId.isEmpty() && pin.bootId != br.left.anchor.bootId)
            continue;
        if (byDay.contains(pin.dayDate))
            byDay[pin.dayDate].share += 1.0;
    }
    return byDay;
}

} // namespace

QString jumpRungAvailability()
{
#ifdef Q_OS_WIN
    return QStringLiteral("not available");
#else
    return QStringLiteral("available");
#endif
}

bool isSelfDating(const InstantInput &in)
{
    if (!in.dateTimeOriginal.isEmpty() && in.offsetTimeOriginal.size() >= 6)
        return true;
    if (!in.gpsDateStamp.isEmpty() && !in.gpsTimeStamp.isEmpty())
        return true;
    if (!in.qtCreationDate.isEmpty() && hasExplicitOffset(in.qtCreationDate))
        return true;
    if (!in.udtaDate.isEmpty() && hasExplicitOffset(in.udtaDate))
        return true;
    return false;
}

Bracket bracketItem(qint64 itemWallMs, const QVector<ClockAnchor> &anchors)
{
    Bracket br;
    const ClockAnchor *left = nullptr;
    const ClockAnchor *right = nullptr;
    for (const ClockAnchor &a : anchors) {
        if (a.wallMs <= itemWallMs) {
            if (!left || a.wallMs > left->wallMs)
                left = &a;
        }
        if (a.wallMs >= itemWallMs) {
            if (!right || a.wallMs < right->wallMs)
                right = &a;
        }
    }
    if (left) {
        br.left.anchor = *left;
        br.left.present = true;
    }
    if (right) {
        br.right.anchor = *right;
        br.right.present = true;
    }
    br.ok = br.left.present && br.right.present;
    if (!br.ok)
        return br;
    br.sameBoot = br.left.anchor.bootId == br.right.anchor.bootId
        && !br.left.anchor.bootId.isEmpty();
    br.jumpMs = jumpMs(br.left.anchor, br.right.anchor);
    br.jumped = br.sameBoot && br.jumpMs != 0;
    br.monoSpanMs = br.right.anchor.monoMs - br.left.anchor.monoMs;
    return br;
}

QVector<WeightedDay> weightBracket(const Bracket &br, qint64 itemWallMs,
                                   const QVector<DayOffset> &days,
                                   const QVector<Confirmation> &pins)
{
    const QVector<WeightedDay> all = sortedDays(mapPairs(br, itemWallMs, days, pins));
    if (daySpan(all) > 3)
        return {};
    return all;
}

bool scheduledSixtyMinuteJump(const Bracket &br, const QVector<DayOffset> &days)
{
    if (!br.ok || !br.jumped || qAbs(br.jumpMs) != 3600000)
        return false;
    const QDate left = QDateTime::fromMSecsSinceEpoch(br.left.anchor.wallMs, QTimeZone::UTC).date();
    const QDate right = QDateTime::fromMSecsSinceEpoch(br.right.anchor.wallMs, QTimeZone::UTC).date();
    QDate d = left;
    while (d < right) {
        const QString key = d.toString(QStringLiteral("yyyy-MM-dd"));
        const QString next = d.addDays(1).toString(QStringLiteral("yyyy-MM-dd"));
        int a = 0;
        int b = 0;
        bool ha = false;
        bool hb = false;
        for (const DayOffset &day : days) {
            if (day.date == key && day.hasOffset) {
                a = day.offsetMin;
                ha = true;
            }
            if (day.date == next && day.hasOffset) {
                b = day.offsetMin;
                hb = true;
            }
        }
        if (ha && hb && b - a == 60)
            return true;
        d = d.addDays(1);
    }
    return false;
}

ShortlistResult rankDays(const ShortlistInput &in)
{
    if (const auto hit = neighbourBound(in))
        return *hit;
    if (const auto hit = gpsSettle(in))
        return *hit;

    if (isSelfDating(in.item.tags)) {
        InstantFacts facts = in.item.facts;
        if (!facts.utc.isValid())
            facts = resolveInstant(in.item.tags, in.days);
        const BindResult b = bindUtc(facts.utc.toMSecsSinceEpoch(), in.days);
        if (b.needsDay || b.dayDate.isEmpty())
            return failClosed(in.days);
        WeightedDay d;
        d.dayDate = b.dayDate;
        d.dayId = b.dayId;
        d.share = 1.0;
        return fromDays(QStringLiteral("R0"), {d}, false, 0, true, {}, in.days);
    }

    const Bracket br = bracketItem(in.item.itemWallMs, in.anchors);
    const int reads = in.anchors.size();
    const bool jumpOk = jumpRungAvailability() == QLatin1String("available");
    if (!br.ok) {
        ShortlistResult r = failClosed(in.days);
        r.anchorReads = reads;
        return r;
    }
    QString reason;
    if (!br.sameBoot)
        reason = QStringLiteral("The phone restarted in between.");
    else if (br.jumped && scheduledSixtyMinuteJump(br, in.days))
        reason = QStringLiteral("The clock moved one hour that night.");
    else if (br.jumped && qAbs(br.jumpMs) == 3600000)
        reason = QStringLiteral("The clock moved one hour.");
    else if (br.jumped)
        reason = QStringLiteral("The clock moved.");
    else
        reason = QStringLiteral("The photo has no time zone.");

    const qint64 itemUtc = in.item.facts.utc.isValid()
        ? in.item.facts.utc.toMSecsSinceEpoch()
        : in.item.itemWallMs;

    if (br.sameBoot && !br.jumped) {
        const BindResult b = bindUtc(itemUtc, in.days);
        if (b.needsDay || b.dayDate.isEmpty()) {
            ShortlistResult r = failClosed(in.days, reason);
            r.anchorReads = reads;
            return r;
        }
        WeightedDay d;
        d.dayDate = b.dayDate;
        d.dayId = b.dayId;
        d.share = 1.0;
        d.uncertaintyMs = endUncertainty(br);
        d.trustedSource = endSource(br);
        const bool trusted = trustedEnd(br.left) || trustedEnd(br.right);
        const ShortlistResult noJump =
            fromDays(trusted ? QStringLiteral("R1") : QStringLiteral("R2"), {d}, true,
                     reads, true, reason, in.days);
#ifndef Q_OS_WIN
        if (jumpOk)
            return noJump;
#else
        Q_UNUSED(noJump);
        Q_UNUSED(jumpOk);
#endif
    }

    const QVector<WeightedDay> mapped =
        sortedDays(mapPairs(br, in.item.itemWallMs, in.days, in.confirmations));
    if (daySpan(mapped) > 3) {
        ShortlistResult r = failClosed(in.days, reason);
        r.anchorReads = reads;
        return r;
    }
    if (mapped.size() == 1 && !nearMidnight(itemUtc) && !mapped.first().dayDate.isEmpty()) {
        return fromDays(QStringLiteral("R3"), mapped, true, reads, br.sameBoot, reason, in.days);
    }

#ifndef Q_OS_WIN
    if (br.jumped && jumpOk) {
        return fromDays(QStringLiteral("R5"), mapped, true, reads, true, reason, in.days);
    }
#endif

    if (!mapped.isEmpty()) {
        return fromDays(QStringLiteral("R4"), mapped, true, reads, br.sameBoot, reason, in.days);
    }

    ShortlistResult r = failClosed(in.days, reason);
    r.anchorReads = reads;
    return r;
}
