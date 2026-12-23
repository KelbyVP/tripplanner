#include "DiaryVM.h"

#include "TripGateViewModel.h"

#include <QSet>

#include <algorithm>

namespace {

QString normalizedTitle(const QString &name)
{
    return name.simplified().toLower();
}

QString normalizedStartKey(const Occasion &occ)
{
    QString raw = occ.start.trimmed();
    if (raw.size() == 4 && raw.at(0).isDigit() && !raw.at(1).isDigit())
        raw.prepend(QLatin1Char('0'));
    return raw;
}

} // namespace

DiaryVM::DiaryVM(QObject *parent)
    : QObject(parent)
{
}

void DiaryVM::setStore(DayEventStore *store)
{
    if (m_store == store)
        return;
    if (m_store)
        QObject::disconnect(m_store, nullptr, this, nullptr);
    m_store = store;
    if (m_store)
        QObject::connect(m_store, &DayEventStore::eventsChanged,
                         this, &DiaryVM::eventsChanged);
}

QVector<Occasion> DiaryVM::paint(const QVector<Occasion> &repoRows, const QDate &date) const
{
    QVector<Occasion> merged = repoRows;
    // TP-15 / TP-17: merge traveler-authored Scope A rows into the diary while
    // deduplicating against synced repository rows by id and (start, title).
    if (m_store && date.isValid()) {
        const QString tripId = TripGateViewModel::instance()->activeTripId();
        for (const DayEventEntry &event : m_store->forDate(date, tripId)) {
            const Occasion local = event.toOccasion();
            int matchIdx = -1;
            if (!local.id.isEmpty()) {
                for (int i = 0; i < merged.size(); ++i) {
                    if (merged.at(i).id == local.id) {
                        matchIdx = i;
                        break;
                    }
                }
            }
            if (matchIdx < 0) {
                const QString localStart = normalizedStartKey(local);
                const QString localTitle = normalizedTitle(local.name);
                if (!localTitle.isEmpty()) {
                    for (int i = 0; i < merged.size(); ++i) {
                        const Occasion &candidate = merged.at(i);
                        if (normalizedTitle(candidate.name) != localTitle)
                            continue;
                        const QString candStart = normalizedStartKey(candidate);
                        if ((!localStart.isEmpty() && candStart == localStart)
                            || (!local.time.isEmpty() && candidate.time == local.time)) {
                            matchIdx = i;
                            break;
                        }
                    }
                }
            }
            if (matchIdx >= 0)
                merged[matchIdx] = local;
            else
                merged.append(local);
        }
        std::sort(merged.begin(), merged.end(), [](const Occasion &a, const Occasion &b) {
            const QString sa = normalizedStartKey(a);
            const QString sb = normalizedStartKey(b);
            if (!sa.isEmpty() && !sb.isEmpty() && sa != sb)
                return sa < sb;
            if (a.start != b.start)
                return a.start < b.start;
            return a.time < b.time;
        });
    }
    return merged;
}

void DiaryVM::save(const DayEventEntry &event)
{
    if (m_store)
        m_store->saveEvent(event);
}

void DiaryVM::remove(const QString &id)
{
    if (m_store)
        m_store->removeEvent(id);
}
