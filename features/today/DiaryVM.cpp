#include "DiaryVM.h"

#include "TripGateViewModel.h"

#include <algorithm>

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
    // TP-15 / TP-17: merge traveler-authored Scope A rows into the diary.
    if (m_store && date.isValid()) {
        const QString tripId = TripGateViewModel::instance()->activeTripId();
        for (const DayEventEntry &event : m_store->forDate(date, tripId))
            merged.append(event.toOccasion());
        std::sort(merged.begin(), merged.end(), [](const Occasion &a, const Occasion &b) {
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
