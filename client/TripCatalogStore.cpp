#include "TripCatalogStore.h"

#include "JsonFileStore.h"

#include <algorithm>

#include <QJsonArray>
#include <QSettings>
#include <QStandardPaths>
#include <QUuid>

QJsonObject TripCatalogEntry::toJson() const
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("name"), name);
    o.insert(QStringLiteral("kind"), kind);
    if (start.isValid())
        o.insert(QStringLiteral("start"), start.toString(Qt::ISODate));
    if (end.isValid())
        o.insert(QStringLiteral("end"), end.toString(Qt::ISODate));
    if (!fixtureKey.isEmpty())
        o.insert(QStringLiteral("fixtureKey"), fixtureKey);
    return o;
}

TripCatalogEntry TripCatalogEntry::fromJson(const QJsonObject &obj)
{
    TripCatalogEntry e;
    e.id = obj.value(QStringLiteral("id")).toString();
    e.name = obj.value(QStringLiteral("name")).toString();
    e.kind = obj.value(QStringLiteral("kind")).toString();
    e.start = QDate::fromString(obj.value(QStringLiteral("start")).toString(), Qt::ISODate);
    e.end = QDate::fromString(obj.value(QStringLiteral("end")).toString(), Qt::ISODate);
    e.fixtureKey = obj.value(QStringLiteral("fixtureKey")).toString();
    return e;
}

TripCatalogStore::TripCatalogStore(QObject *parent)
    : QObject(parent)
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

TripCatalogEntry TripCatalogStore::find(const QString &id) const
{
    for (const TripCatalogEntry &t : m_trips) {
        if (t.id == id)
            return t;
    }
    return {};
}

void TripCatalogStore::saveTrip(const TripCatalogEntry &trip)
{
    if (trip.id.isEmpty())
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

    save();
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
    if (m_lastTripId == id) {
        m_lastTripId.clear();
        QSettings settings(settingsOrg(), settingsApp());
        settings.remove(QStringLiteral("last_trip_id"));
        emit lastTripIdChanged();
    }
    save();
    emit tripsChanged();
}

void TripCatalogStore::clear()
{
    m_trips.clear();
    m_lastTripId.clear();
    save();
    QSettings settings(settingsOrg(), settingsApp());
    settings.remove(QStringLiteral("last_trip_id"));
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
    QSettings settings(settingsOrg(), settingsApp());
    if (id.isEmpty())
        settings.remove(QStringLiteral("last_trip_id"));
    else
        settings.setValue(QStringLiteral("last_trip_id"), id);
    emit lastTripIdChanged();
}

void TripCatalogStore::load()
{
    m_trips.clear();
    QJsonObject body;
    if (JsonFileStore::read(storagePath(), &body)) {
        const QJsonArray arr = body.value(QStringLiteral("trips")).toArray();
        for (const QJsonValue &v : arr) {
            const TripCatalogEntry e = TripCatalogEntry::fromJson(v.toObject());
            if (!e.id.isEmpty() && !e.name.isEmpty())
                m_trips.append(e);
        }
    }

    QSettings settings(settingsOrg(), settingsApp());
    m_lastTripId = settings.value(QStringLiteral("last_trip_id")).toString();
}

void TripCatalogStore::save() const
{
    QJsonArray arr;
    for (const TripCatalogEntry &t : m_trips)
        arr.append(t.toJson());
    QJsonObject body;
    body.insert(QStringLiteral("trips"), arr);
    JsonFileStore::write(storagePath(), body);
}

QString TripCatalogStore::defaultStoragePath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/trip_catalog.json");
}

QString TripCatalogStore::settingsOrg() const
{
    return QStringLiteral("KelbyVP");
}

QString TripCatalogStore::settingsApp() const
{
    return QStringLiteral("TripPlanner");
}
