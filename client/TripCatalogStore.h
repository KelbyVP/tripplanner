#pragma once

#include "store/CatalogSyncMarks.h"
#include "store/ScopedCatalogStore.h"

#include <QDate>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>

/// One device-local trip row for the trip gate (TP-13).
struct TripCatalogEntry {
    QString id;
    QString name;
    QString kind; // cruise | road | general (kit vocabulary pack)
    QDate start;
    QDate end;
    QString fixtureKey; // non-empty when this row is the Escape fixture

    QJsonObject toJson() const;
    static TripCatalogEntry fromJson(const QJsonObject &obj);
};

/// Device-local trip list + last-open id backed by scoped WAL SQLite; no network.
class TripCatalogStore : public QObject
{
    Q_OBJECT

public:
    explicit TripCatalogStore(QObject *parent = nullptr);

    void setStoragePath(const QString &path);
    QString storagePath() const;
    QString databasePath() const;

    void setScopeId(const QString &scopeId);
    QString scopeId() const { return m_scopeId; }

    QVector<TripCatalogEntry> trips() const { return m_trips; }
    TripCatalogEntry find(const QString &id) const;

    void saveTrip(const TripCatalogEntry &trip,
                  CatalogWriteOrigin origin = CatalogWriteOrigin::Local,
                  const QString &remoteUpdated = QString());
    void removeTrip(const QString &id);
    /// Wipes this device's local mirror and its sync ledger, and nothing else.
    /// It never deletes anything on the server: rows dropped here come back on
    /// the next refresh, and a pending delete or unpushed edit is abandoned
    /// with them. Traveler deletes go through remove*(), which tombstones the
    /// row so it is pushed. Nothing in the app calls clear() today; it is the
    /// local reset the tests and a future sign-out rely on.
    void clear();

    CatalogSyncMarks syncMarks() const;

    QString lastTripId() const;
    void setLastTripId(const QString &id);

signals:
    void tripsChanged();
    void lastTripIdChanged();

private:
    void load();
    void persistLastTripId(const QString &id);
    QString defaultStoragePath() const;

    QVector<TripCatalogEntry> m_trips;
    QString m_storagePath;
    QString m_scopeId{QStringLiteral("default")};
    QString m_lastTripId;
    mutable ScopedCatalogStore m_backend;
};
