#include "TripCatalogStore.h"

#include "AppPaths.h"
#include "ISettingsStore.h"

#include <algorithm>

TripCatalogStore::TripCatalogStore(QObject *parent)
    : QObject(parent)
    , m_backend(QStringLiteral("trips"), QStringLiteral("trips"))
{
    load();
}

void TripCatalogStore::setStoragePath(const QString &path)
{
    if (m_storagePath == path)
        return;
    m_storagePath = path;
    load();
}

QString TripCatalogStore::storagePath() const
{
    return m_storagePath.isEmpty() ? defaultStoragePath() : m_storagePath;
}

QString TripCatalogStore::databasePath() const
{
    return m_backend.databasePath();
}

void TripCatalogStore::setScopeId(const QString &scopeId)
{
    const QString normalized = ScopedCatalogStore::normalizeScopeId(scopeId);
    if (m_scopeId == normalized)
        return;
    const QString prevLast = m_lastTripId;
    m_scopeId = normalized;
    load();
    emit tripsChanged();
    if (m_lastTripId != prevLast)
        emit lastTripIdChanged();
}

TripCatalogEntry TripCatalogStore::find(const QString &id) const
{
    for (const TripCatalogEntry &t : m_trips) {
        if (t.id == id)
            return t;
    }
    return {};
}

void TripCatalogStore::saveTrip(const TripCatalogEntry &trip, CatalogWriteOrigin origin,
                                const QString &remoteUpdated)
{
    if (trip.id.isEmpty())
        return;

    m_backend.configure(storagePath(), m_scopeId);
    CatalogSyncMarks marks(m_backend);
    if (origin == CatalogWriteOrigin::Remote && marks.tombstoned(trip.id))
        return;

    bool found = false;
    for (int i = 0; i < m_trips.size(); ++i) {
        if (m_trips.at(i).id == trip.id) {
            m_trips[i] = trip;
            found = true;
            break;
        }
    }
    if (!found)
        m_trips.append(trip);

    m_backend.upsert(trip.id, trip.toJson());
    if (origin == CatalogWriteOrigin::Remote)
        marks.noteRemote(trip.id, remoteUpdated);
    else if (trip.fixtureKey.isEmpty())
        marks.noteLocal(trip.id);
    emit tripsChanged();
}

void TripCatalogStore::removeTrip(const QString &id)
{
    const auto before = m_trips.size();
    m_trips.erase(std::remove_if(m_trips.begin(), m_trips.end(),
                                 [&](const TripCatalogEntry &t) { return t.id == id; }),
                  m_trips.end());
    if (m_trips.size() == before)
        return;

    m_backend.configure(storagePath(), m_scopeId);
    m_backend.remove(id);
    CatalogSyncMarks(m_backend).noteTombstone(id);

    if (m_lastTripId == id) {
        m_lastTripId.clear();
        persistLastTripId(QString());
        emit lastTripIdChanged();
    }
    emit tripsChanged();
}

void TripCatalogStore::clear()
{
    m_trips.clear();
    m_lastTripId.clear();
    m_backend.configure(storagePath(), m_scopeId);
    m_backend.clearScope();
    CatalogSyncMarks(m_backend).clear();
    persistLastTripId(QString());
    emit tripsChanged();
    emit lastTripIdChanged();
}

QString TripCatalogStore::lastTripId() const
{
    return m_lastTripId;
}

void TripCatalogStore::setLastTripId(const QString &id)
{
    if (m_lastTripId == id)
        return;
    m_lastTripId = id;
    m_backend.configure(storagePath(), m_scopeId);
    persistLastTripId(id);
    emit lastTripIdChanged();
}

void TripCatalogStore::persistLastTripId(const QString &id)
{
    m_backend.setMetaValue(QStringLiteral("last_trip_id"), id);
    if (m_scopeId == QLatin1String("default")) {
        QSettingsStore settings;
        if (id.isEmpty())
            settings.remove(QStringLiteral("last_trip_id"));
        else
            settings.setValue(QStringLiteral("last_trip_id"), id);
    }
}

void TripCatalogStore::load()
{
    m_trips.clear();
    m_backend.configure(storagePath(), m_scopeId);
    const QVector<QJsonObject> rows = m_backend.loadAll();
    for (const QJsonObject &obj : rows) {
        const TripCatalogEntry e = TripCatalogEntry::fromJson(obj);
        if (!e.id.isEmpty() && !e.name.isEmpty())
            m_trips.append(e);
    }

    QStringList ids;
    QStringList fixtures;
    ids.reserve(m_trips.size());
    for (const TripCatalogEntry &e : m_trips) {
        ids.append(e.id);
        if (!e.fixtureKey.isEmpty())
            fixtures.append(e.id);
    }
    CatalogSyncMarks(m_backend).migrateLegacyRows(ids, fixtures);

    bool foundMeta = false;
    const QString storedLast =
        m_backend.metaValue(QStringLiteral("last_trip_id"), &foundMeta);
    if (foundMeta) {
        m_lastTripId = storedLast;
    } else if (m_scopeId == QLatin1String("default")) {
        QSettingsStore settings;
        m_lastTripId = settings.value(QStringLiteral("last_trip_id")).toString();
    } else {
        m_lastTripId.clear();
    }
}

CatalogSyncMarks TripCatalogStore::syncMarks() const
{
    m_backend.configure(storagePath(), m_scopeId);
    return CatalogSyncMarks(m_backend);
}

QString TripCatalogStore::defaultStoragePath() const
{
    return AppPaths::appData() + QStringLiteral("/trip_catalog.sqlite");
}
