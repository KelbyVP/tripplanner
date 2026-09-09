#include "OccasionMapper.h"

#include "TimeDomain.h"
#include "TripDataParser.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QLatin1Char>
#include <QLatin1String>
#include <QSet>

#include <algorithm>

namespace {

/// K10, first leg. The locked critical-kind set, read off the Brief 05 port
/// template: the return-to-ship row carries kind `transit`. This is DATA, not
/// copy - the row is red because the seed says what it is, so a curator who
/// moves the return time moves the red row with it, and no mapper ever writes
/// `false` over it.
///
/// The set is deliberately keyed on `kind` rather than on a title, because
/// matching a title would be matching authored copy, which K6 forbids.
///
/// Kind is NECESSARY but not SUFFICIENT. Brief 05 gives `port.transit.ashore`
/// (08:00-09:00) and `port.transit.return` (15:00-16:30) the SAME kind, so a
/// rule keyed on kind alone paints two red rows on every seeded port day and
/// the traveler cannot tell which one is the gangway close.
const QSet<QString> &criticalKinds()
{
    static const QSet<QString> kinds{QStringLiteral("transit")};
    return kinds;
}

/// K10, the naming leg: true when the row ENDS at the day's all-aboard time.
/// `port.transit.return` runs 15:00-16:30 against an `all_aboard` of 16:30, so
/// the END is what identifies it; a rule keyed on start would fire on no seeded
/// row at all. The ashore transit row shares the kind and ends at 09:00, so
/// this is exactly what separates the two.
///
/// Both sides are compared as minutes when both parse; otherwise as text, so a
/// curator who typed the same unpadded value in both places still gets the red
/// row rather than silently losing it to a format mismatch.
bool matchesAllAboard(const QString &edge, const QString &allAboard)
{
    const QString aboard = allAboard.trimmed();
    if (aboard.isEmpty())
        return false;
    const int edgeMinutes = OccasionMapper::shipTimeMinutes(edge);
    const int aboardMinutes = OccasionMapper::shipTimeMinutes(aboard);
    if (edgeMinutes >= 0 && aboardMinutes >= 0)
        return edgeMinutes == aboardMinutes;
    return edge.trimmed() == aboard;
}

/// Brief 05 K13, the same order timeline_lib.sortOccasions gives: start
/// ascending, a row with no usable start last, then label, then id. Ending on
/// id makes it a total order, so two rows of one day never tie.
bool earlierOccasion(const OccasionMapper::OccasionDraft &a,
                     const OccasionMapper::OccasionDraft &b)
{
    const int aMinutes = OccasionMapper::shipTimeMinutes(a.start);
    const int bMinutes = OccasionMapper::shipTimeMinutes(b.start);
    if (aMinutes != bMinutes) {
        if (aMinutes < 0)
            return false;
        if (bMinutes < 0)
            return true;
        return aMinutes < bMinutes;
    }
    if (a.label != b.label)
        return a.label < b.label;
    return a.id < b.id;
}

QString stringAt(const QJsonObject &item, const char *key)
{
    return item.value(QLatin1String(key)).toString();
}

/// One sorted draft as the diary paints it. Every display value here is either
/// copied from the row or derived from it. Nothing is invented (K10).
Occasion paintedRow(const OccasionMapper::OccasionDraft &draft)
{
    Occasion row;
    row.id = draft.id;
    row.dayId = draft.dayId;
    row.kind = draft.kind;
    row.start = draft.start; // K12: raw, because the artwork key is built from it
    row.end = draft.end;
    row.time = OccasionMapper::formatShipTime(draft.start);
    row.clock = clockOf(row.time);
    row.meridiem = meridiemOf(row.time);
    const QString label = draft.label.trimmed();
    row.name = label.isEmpty() ? draft.kind : label;
    row.note = draft.dressCode;
    row.eyebrow = draft.eyebrow;
    row.detail = draft.detail;
    // `critical` is decided over the whole day, not over one row - see
    // criticalIndexOf - so it is stamped by the caller.
    return row;
}

/// K10, the whole rule. Returns the index of the day's one red row in `sorted`,
/// or -1 when the day has no gangway to cross.
///
/// `kind` says a row IS a crossing; it never says WHICH one, and Brief 05 gives
/// a port day two of them (`port.transit.ashore` 08:00-09:00 and
/// `port.transit.return` 15:00-16:30). Two legs answer that:
///
///   NAMED     the day's `all_aboard` matches a transit row's end. The day
///             said which crossing this is, so it wins outright.
///   FALLBACK  otherwise, the LAST transit row of the day - the crossing
///             nearest the deadline. `sorted` is start-ascending, so that is
///             simply the last matching index.
///
/// The fallback is not a softening of the rule; it is what makes the rule whole.
/// An exact-match join on `all_aboard` ALONE is an un-owned join between two
/// independently edited values, and it lost the red row on three shapes the
/// seed and the curator both produce:
///
///   - `ashoreDefFor` seeds no `all_aboard` on the embark and disembark days,
///     and each carries exactly one transit row ("Embark / muster" 14:00-17:00
///     before the ship leaves New York, and the morning walk-off in Barcelona).
///     The hardest deadline of the sailing painted in the same ink as dinner.
///   - reference-trip-data.js documents replacing a port's seeded call times
///     with the real NCL ones. A curator who does that without also editing the
///     occasion row's end lost the warning on the day they had just corrected.
///   - two transit rows that share an end - the ashore row stretched to the
///     gangway close, which the server accepts - both matched, and the red
///     landed on the 08:00 row as well. Only one row may be red.
///
/// A row with no usable start cannot be the fallback: the fallback means
/// "nearest the deadline", and a row with no readable clock is at no distance
/// from anything. It can still be NAMED, because that leg reads the end.
int criticalIndexOf(const QVector<OccasionMapper::OccasionDraft> &sorted)
{
    int named = -1;
    int latest = -1;
    for (int i = 0; i < sorted.size(); ++i) {
        const OccasionMapper::OccasionDraft &draft = sorted.at(i);
        if (!criticalKinds().contains(draft.kind))
            continue;
        if (matchesAllAboard(draft.end, draft.allAboard))
            named = i; // ascending, so the last match is the latest-starting
        if (OccasionMapper::shipTimeMinutes(draft.start) >= 0)
            latest = i;
    }
    return named >= 0 ? named : latest;
}

} // namespace

namespace OccasionMapper {

int shipTimeMinutes(const QString &hhmm)
{
    // The canonical parse lives in TimeDomain (TDD 01 6.4.3). The only thing
    // the diary adds is tolerance for surrounding whitespace, so the trim is
    // the whole of this function's own behaviour.
    return TimeDomain::parseShipHhmm(QStringView(hhmm).trimmed());
}

QString formatShipTime(const QString &hhmm)
{
    const int total = shipTimeMinutes(hhmm);
    if (total < 0)
        return {};
    // The twelve-hour wrap and the minute pad are TimeDomain's, byte for byte.
    // Only the meridiem is genuinely different output, so only it stays here.
    const QString suffix =
        total < 720 ? QStringLiteral("AM") : QStringLiteral("PM");
    return TimeDomain::formatShip12(total) + QLatin1Char(' ') + suffix;
}

QVector<Occasion> mapOccasions(QVector<OccasionDraft> drafts)
{
    std::stable_sort(drafts.begin(), drafts.end(), earlierOccasion);
    // One decision per DAY, taken over the sorted rows, because "the row
    // nearest the deadline" is not a fact any single row carries. Stamping it
    // here is also what keeps TripData.h's "the one entry of the day" true by
    // construction rather than by a predicate that happens to match once.
    const int critical = criticalIndexOf(drafts);
    QVector<Occasion> rows;
    rows.reserve(drafts.size());
    for (int i = 0; i < drafts.size(); ++i) {
        rows.append(paintedRow(drafts.at(i)));
        const bool isCritical = (i == critical);
        rows.last().critical = isCritical;
        if (isCritical && matchesAllAboard(drafts.at(i).end, drafts.at(i).allAboard)) {
            const QString allAboardTime = OccasionMapper::formatShipTime(drafts.at(i).allAboard);
            if (!allAboardTime.isEmpty()) {
                rows.last().time = allAboardTime;
                rows.last().clock = clockOf(rows.last().time);
                rows.last().meridiem = meridiemOf(rows.last().time);
            }
            rows.last().name = QStringLiteral("All aboard");
            if (rows.last().eyebrow.isEmpty())
                rows.last().eyebrow = QStringLiteral("RETURN TO SHIP");
            if (rows.last().note.isEmpty() || rows.last().note == QStringLiteral("casual"))
                rows.last().note = QStringLiteral("Gangway closes · ship departs");
        }
    }
    return rows;
}

QVector<Occasion> mapOccasionItems(const QJsonArray &items, const QString &visibleDayId,
                                   const QString &allAboard)
{
    QVector<OccasionDraft> drafts;
    drafts.reserve(items.size());
    for (const QJsonValue &value : items) {
        if (!value.isObject())
            continue;
        const QJsonObject item = value.toObject();
        OccasionDraft draft;
        draft.id = stringAt(item, "id");
        // K8: the caller's day wins, so a row can never be painted under a day
        // the caller did not ask for.
        draft.dayId =
            visibleDayId.isEmpty() ? stringAt(item, "day") : visibleDayId;
        draft.kind = stringAt(item, "kind");
        draft.label = stringAt(item, "label");
        draft.start = stringAt(item, "start");
        draft.end = stringAt(item, "end");
        draft.dressCode = stringAt(item, "dress_code");
        draft.eyebrow = stringAt(item, "eyebrow");
        draft.detail = stringAt(item, "detail");
        // Day-level, so it is stamped on every row of the day rather than read
        // off the item: `all_aboard` is a `days` column, never an occasion one.
        draft.allAboard = allAboard;
        drafts.append(draft);
    }
    return mapOccasions(drafts);
}

} // namespace OccasionMapper
