#pragma once

#include "TripData.h"
#include "store/CatalogSyncMarks.h"
#include "store/ScopedCatalogStore.h"

#include <QDate>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>

/// Traveler-authored diary row (TP-15). Trip Scope A — whole party (TP-16).
struct DayEventEntry {
    QString id;
    QString tripId;
    QDate date;
    QString start; // HH:mm ship time
    QString name;
    QString note;
    QString detail;
    /// Always trip Scope A for this wave — no subset picker.
    QString scope{QStringLiteral("Trip")};
    QString kind{QStringLiteral("other")};

    Occasion toOccasion() const;
    QJsonObject toJson() const;
    static DayEventEntry fromJson(const QJsonObject &obj);
};

class DayEventStore : public QObject
{
    Q_OBJECT

public:
    explicit DayEventStore(QObject *parent = nullptr);
    static DayEventStore *defaultStore();

    void setStoragePath(const QString &path);
    QString storagePath() const;
    QString databasePath() const;

    void setScopeId(const QString &scopeId);
    QString scopeId() const { return m_scopeId; }

    QVector<DayEventEntry> events() const { return m_events; }
    QVector<DayEventEntry> forDate(const QDate &date, const QString &tripId = QString()) const;

    void saveEvent(const DayEventEntry &event,
                   CatalogWriteOrigin origin = CatalogWriteOrigin::Local,
                   const QString &remoteUpdated = QString());
    void removeEvent(const QString &id);
    /// Wipes this device's local mirror and its sync ledger, and nothing else.
    /// It never deletes anything on the server: rows dropped here come back on
    /// the next refresh, and a pending delete or unpushed edit is abandoned
    /// with them. Traveler deletes go through remove*(), which tombstones the
    /// row so it is pushed. Nothing in the app calls clear() today; it is the
    /// local reset the tests and a future sign-out rely on.
    void clear();

    CatalogSyncMarks syncMarks() const;

signals:
    void eventsChanged();

private:
    void load();
    QString defaultStoragePath() const;

    QVector<DayEventEntry> m_events;
    QString m_storagePath;
    QString m_scopeId{QStringLiteral("default")};
    mutable ScopedCatalogStore m_backend;
};
