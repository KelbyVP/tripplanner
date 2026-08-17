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
    QDate lo = QDate::fromString(days.first().dayDate, QStringLiteral("yyyy-MM-dd"));
    QDate hi = lo;
    for (const WeightedDay &d : days) {
        const QDate cur = QDate::fromString(d.dayDate, QStringLiteral("yyyy-MM-dd"));
        if (cur.isValid() && cur > hi)
            hi = cur;
    }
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

QVector<WeightedDay> finalizeDays(QMap<QString, WeightedDay> byDay)
{
    QVector<WeightedDay> out;
    for (auto it = byDay.begin(); it != byDay.end(); ++it)
        out.append(it.value());
    sortWeighted(&out);
    if (out.size() > 3)
        out.resize(3);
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

std::optional<ShortlistResult> confirmationSettle(const ShortlistInput &in)
{
    if (in.confirmations.isEmpty())
        return std::nullopt;
    const Confirmation &pin = in.confirmations.first();
    if (pin.dayDate.isEmpty())
        return std::nullopt;
    WeightedDay d;
    d.dayDate = pin.dayDate;
    d.dayId = pin.dayDate;
    d.share = 1.0;
    d.trustedSource = QStringLiteral("user_confirmed");
    return fromDays(QStringLiteral("5c"), {d}, true, 0, true, {}, in.days);
}

QVector<int> candidateTzs(const Bracket &br)
{
    QVector<int> tzs;
    auto add = [&](const BracketEnd &end) {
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
    QMap<QString, WeightedDay> byDay;
    if (!br.ok)
        return {};
    const QString src = endSource(br);
    const qint64 unc = endUncertainty(br);
    if (br.jumped && br.sameBoot) {
        const BindResult a = bindUtc(br.left.anchor.wallMs, days);
        const BindResult b = bindUtc(br.right.anchor.wallMs, days);
        addMapped(&byDay, a, 0.5, br.left.anchor.uncertaintyMs, br.left.anchor.trustedSource);
        addMapped(&byDay, b, 0.5, br.right.anchor.uncertaintyMs, br.right.anchor.trustedSource);
        const qint64 leftSkew = bootWall(br.left.anchor);
        for (qint64 skew : candidateSkews(br)) {
            const BindResult mid = bindUtc(itemWallMs - (skew - leftSkew), days);
            addMapped(&byDay, mid, 0.0, unc, src);
        }
    } else {
        const BindResult mid = bindUtc(itemWallMs, days);
        addMapped(&byDay, mid, 1.0, unc, src);
        for (int tz : candidateTzs(br)) {
            Q_UNUSED(tz);
            addMapped(&byDay, mid, 0.0, unc, src);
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
    return finalizeDays(byDay);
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
    if (const auto hit = confirmationSettle(in))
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
    else if (br.jumped)
        reason = QStringLiteral("The clock moved one hour.");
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

    QMap<QString, WeightedDay> mapped;
    const QVector<int> tzs = candidateTzs(br);
    const QVector<qint64> skews = candidateSkews(br);
    const qint64 leftSkew = bootWall(br.left.anchor);
    const int pairs = qMax(1, skews.size() * qMax(1, tzs.size()));
    const double share = 1.0 / pairs;
    for (qint64 skew : skews) {
        for (int tz : tzs) {
            Q_UNUSED(tz);
            const qint64 utc = itemUtc - (skew - leftSkew);
            addMapped(&mapped, bindUtc(utc, in.days), share, endUncertainty(br),
                      endSource(br));
        }
    }
    QVector<WeightedDay> uniq = finalizeDays(mapped);
    if (uniq.size() == 1 && !nearMidnight(itemUtc) && !uniq.first().dayDate.isEmpty()) {
        return fromDays(QStringLiteral("R3"), uniq, true, reads, br.sameBoot, reason, in.days);
    }

    if (!uniq.isEmpty() && daySpan(uniq) <= 3) {
        return fromDays(QStringLiteral("R4"), uniq, true, reads, br.sameBoot, reason, in.days);
    }

    if (br.sameBoot && br.jumped) {
        const QVector<WeightedDay> weighted =
            weightBracket(br, in.item.itemWallMs, in.days, in.confirmations);
        const ShortlistResult jump =
            fromDays(QStringLiteral("R5"), weighted, true, reads, true, reason, in.days);
#ifndef Q_OS_WIN
        if (jumpOk)
            return jump;
#else
        Q_UNUSED(jump);
#endif
    }

    ShortlistResult r = failClosed(in.days, reason);
    r.anchorReads = reads;
    return r;
}
