#include "OccasionMapper.h"

#include "TripDataParser.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QLatin1Char>
#include <QLatin1String>
#include <QSet>

#include <algorithm>

namespace {

/// K10. The locked critical-kind set, read off the Brief 05 port template: the
/// return-to-ship row carries kind `transit`. This is DATA, not copy - the row
/// is red because the seed says what it is, so a curator who moves the return
/// time moves the red row with it, and no mapper ever writes `false` over it.
///
/// The set is deliberately keyed on `kind` rather than on a title, because
/// matching a title would be matching authored copy, which K6 forbids.
const QSet<QString> &criticalKinds()
{
    static const QSet<QString> kinds{QStringLiteral("transit")};
    return kinds;
}

/// K10, second leg. True when the row starts at the day's all-aboard time.
/// Both sides are compared as minutes when both parse; otherwise as text, so a
/// curator who typed the same unpadded value in both places still gets the red
/// row rather than silently losing it to a format mismatch.
bool matchesAllAboard(const QString &start, const QString &allAboard)
{
    const QString aboard = allAboard.trimmed();
    if (aboard.isEmpty())
        return false;
    const int startMinutes = OccasionMapper::shipTimeMinutes(start);
    const int aboardMinutes = OccasionMapper::shipTimeMinutes(aboard);
    if (startMinutes >= 0 && aboardMinutes >= 0)
        return startMinutes == aboardMinutes;
    return start.trimmed() == aboard;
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
    row.critical = criticalKinds().contains(draft.kind)
        || matchesAllAboard(draft.start, draft.allAboard);
    return row;
}

} // namespace

namespace OccasionMapper {

int shipTimeMinutes(const QString &hhmm)
{
    const QString value = hhmm.trimmed();
    if (value.size() != 5 || value.at(2) != QLatin1Char(':'))
        return -1;
    for (const int at : {0, 1, 3, 4}) {
        const QChar digit = value.at(at);
        if (digit < QLatin1Char('0') || digit > QLatin1Char('9'))
            return -1;
    }
    const int hours = value.left(2).toInt();
    const int minutes = value.mid(3, 2).toInt();
    if (hours > 23 || minutes > 59)
        return -1;
    return hours * 60 + minutes;
}

QString formatShipTime(const QString &hhmm)
{
    const int total = shipTimeMinutes(hhmm);
    if (total < 0)
        return {};
    const int hours = total / 60;
    const int minutes = total % 60;
    // 00 and 12 both read as 12; the rest is the usual twelve-hour wrap.
    const int shown = ((hours + 11) % 12) + 1;
    const QString suffix =
        hours < 12 ? QStringLiteral("AM") : QStringLiteral("PM");
    return QStringLiteral("%1:%2 %3")
        .arg(shown)
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(suffix);
}

QVector<Occasion> mapOccasions(QVector<OccasionDraft> drafts)
{
    std::stable_sort(drafts.begin(), drafts.end(), earlierOccasion);
    QVector<Occasion> rows;
    rows.reserve(drafts.size());
    for (const OccasionDraft &draft : drafts)
        rows.append(paintedRow(draft));
    return rows;
}

QVector<Occasion> mapOccasionItems(const QJsonArray &items, const QString &visibleDayId)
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
        drafts.append(draft);
    }
    return mapOccasions(drafts);
}

} // namespace OccasionMapper
