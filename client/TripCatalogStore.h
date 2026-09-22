#pragma once

#include <QDate>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>

/// One device-local trip row for the trip gate (TP-13).
/// Not a PocketBase trips row yet — create still lands here until sync write.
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

/// Device-local trip list + last-open id. JsonFileStore only; no network.
class TripCatalogStore : public QObject
{
    Q_OBJECT

public:
    explicit TripCatalogStore(QObject *parent = nullptr);

    void setStoragePath(const QString &path);
    QString storagePath() const;

    QVector<TripCatalogEntry> trips() const { return m_trips; }
    TripCatalogEntry find(const QString &id) const;

    void saveTrip(const TripCatalogEntry &trip);
    void removeTrip(const QString &id);
    void clear();

    QString lastTripId() const;
    void setLastTripId(const QString &id);

signals:
    void tripsChanged();
    void lastTripIdChanged();

private:
    void load();
    void save() const;
    QString defaultStoragePath() const;
    QString settingsOrg() const;
    QString settingsApp() const;

    QVector<TripCatalogEntry> m_trips;
    QString m_storagePath;
    QString m_lastTripId;
};
