#include "OccasionMapper.h"

#include "TripDataParser.h"

#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>

#include <algorithm>

int shipTimeMinutes(const QString &hhmm)
{
    const QString s = hhmm.trimmed();
    static const QRegularExpression re(QStringLiteral("^(\\d{2}):(\\d{2})$"));
    const QRegularExpressionMatch m = re.match(s);
    if (!m.hasMatch())
        return -1;
    const int h = m.captured(1).toInt();
    const int min = m.captured(2).toInt();
    if (h > 23 || min > 59)
        return -1;
    return h * 60 + min;
}

QString formatShipTime(const QString &hhmm)
{
    const int minutes = shipTimeMinutes(hhmm);
    if (minutes < 0)
        return {};
    const int h = minutes / 60;
    const int m = minutes % 60;
    const bool pm = h >= 12;
    int h12 = h % 12;
    if (h12 == 0)
        h12 = 12;
    return QStringLiteral("%1:%2 %3")
        .arg(h12)
        .arg(m, 2, 10, QLatin1Char('0'))
        .arg(pm ? QStringLiteral("PM") : QStringLiteral("AM"));
}

bool isCriticalReturn(const QString &kind, const QString &label)
{
    Q_UNUSED(kind);
    return label.trimmed() == QLatin1String("Return to ship");
}

namespace {

Occasion toOccasion(const OccasionDraft &draft)
{
    Occasion row;
    row.id = draft.id;
    row.dayId = draft.dayId;
    row.start = draft.start;
    row.time = formatShipTime(draft.start);
    row.clock = clockOf(row.time);
    row.meridiem = meridiemOf(row.time);
    row.name = draft.label.isEmpty() ? draft.kind : draft.label;
    row.note = draft.dressCode;
    row.eyebrow = draft.eyebrow;
    row.detail = draft.detail;
    row.critical = isCriticalReturn(draft.kind, draft.label);
    row.kind = draft.kind;
    row.end = draft.end;
    return row;
}

bool occasionDraftLess(const OccasionDraft &a, const OccasionDraft &b)
{
    const int ma = shipTimeMinutes(a.start);
    const int mb = shipTimeMinutes(b.start);
    const bool aEmpty = ma < 0;
    const bool bEmpty = mb < 0;
    if (aEmpty && bEmpty) {
        if (a.label != b.label)
            return a.label < b.label;
        return a.id < b.id;
    }
    if (aEmpty)
        return false;
    if (bEmpty)
        return true;
    if (ma != mb)
        return ma < mb;
    if (a.label != b.label)
        return a.label < b.label;
    return a.id < b.id;
}

} // namespace

QVector<Occasion> mapOccasions(const QVector<OccasionDraft> &drafts)
{
    QVector<OccasionDraft> sorted = drafts;
    std::sort(sorted.begin(), sorted.end(), occasionDraftLess);
    QVector<Occasion> out;
    out.reserve(sorted.size());
    for (const OccasionDraft &draft : sorted)
        out.append(toOccasion(draft));
    return out;
}

QVector<Occasion> mapOccasionItems(const QJsonArray &items,
                                   const QString &visibleDayId)
{
    QVector<OccasionDraft> drafts;
    drafts.reserve(items.size());
    for (const QJsonValue &value : items) {
        if (!value.isObject())
            continue;
        const QJsonObject obj = value.toObject();
        OccasionDraft draft;
        draft.id = obj.value(QStringLiteral("id")).toString();
        draft.dayId = visibleDayId.isEmpty()
            ? obj.value(QStringLiteral("day")).toString()
            : visibleDayId;
        draft.kind = obj.value(QStringLiteral("kind")).toString();
        draft.label = obj.value(QStringLiteral("label")).toString();
        draft.start = obj.value(QStringLiteral("start")).toString();
        draft.end = obj.value(QStringLiteral("end")).toString();
        draft.dressCode = obj.value(QStringLiteral("dress_code")).toString();
        draft.eyebrow = obj.value(QStringLiteral("eyebrow")).toString();
        draft.detail = obj.value(QStringLiteral("detail")).toString();
        drafts.append(draft);
    }
    return mapOccasions(drafts);
}
