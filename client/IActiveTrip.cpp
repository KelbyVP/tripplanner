#include "IActiveTrip.h"

IActiveTrip::IActiveTrip(TripCatalogStore *store)
    : m_store(store)
{
}

void IActiveTrip::bind(TripCatalogStore *store)
{
    m_store = store;
}

TripCatalogEntry IActiveTrip::entry() const
{
    if (!m_store || m_id.isEmpty())
        return {};
    return m_store->find(m_id);
}

QString IActiveTrip::name() const
{
    return entry().name;
}

QString IActiveTrip::kind() const
{
    return entry().kind;
}

QString IActiveTrip::startIso() const
{
    const QDate d = entry().start;
    return d.isValid() ? d.toString(Qt::ISODate) : QString();
}

QString IActiveTrip::endIso() const
{
    const QDate d = entry().end;
    return d.isValid() ? d.toString(Qt::ISODate) : QString();
}

bool IActiveTrip::select(const QString &id)
{
    if (m_id == id)
        return false;
    m_id = id;
    if (m_store)
        m_store->setLastTripId(id);
    return true;
}

IActiveTrip::Pick IActiveTrip::pickLastOpen() const
{
    Pick pick;
    if (!m_store)
        return pick;

    const QString last = m_store->lastTripId();
    if (!last.isEmpty() && !m_store->find(last).id.isEmpty()) {
        pick.id = last;
        return pick;
    }

    const QVector<TripCatalogEntry> all = m_store->trips();
    if (all.size() == 1) {
        pick.id = all.first().id;
        return pick;
    }
    if (all.size() > 1)
        pick.openSelect = true;
    return pick;
}
