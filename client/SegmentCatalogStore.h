#pragma once

#include "store/CatalogSyncMarks.h"
#include "store/ScopedCatalogStore.h"

#include <QDate>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QVector>

/// Device-local segment row (product-spec §3.1). TP-14 Plan tiles write these.
struct SegmentCatalogEntry {
    QString id;
    QString tripId;
    QString kind; // sail | flight | drive | stay
    QString operatorName;
    QDate start;
    QDate end;

    QJsonObject toJson() const;
    static SegmentCatalogEntry fromJson(const QJsonObject &obj);
};

class SegmentCatalogStore : public QObject
{
    Q_OBJECT

public:
    explicit SegmentCatalogStore(QObject *parent = nullptr);

    void setStoragePath(const QString &path);
    QString storagePath() const;
    QString databasePath() const;

    void setScopeId(const QString &scopeId);
    QString scopeId() const { return m_scopeId; }

    QVector<SegmentCatalogEntry> segments() const { return m_segments; }
    QVector<SegmentCatalogEntry> forTrip(const QString &tripId) const;

    void saveSegment(const SegmentCatalogEntry &seg,
                     CatalogWriteOrigin origin = CatalogWriteOrigin::Local,
                     const QString &remoteUpdated = QString());
    void removeSegment(const QString &id);
    /// Wipes this device's local mirror and its sync ledger, and nothing else.
    /// It never deletes anything on the server: rows dropped here come back on
    /// the next refresh, and a pending delete or unpushed edit is abandoned
    /// with them. Traveler deletes go through remove*(), which tombstones the
    /// row so it is pushed. Nothing in the app calls clear() today; it is the
    /// local reset the tests and a future sign-out rely on.
    void clear();

    CatalogSyncMarks syncMarks() const;

signals:
    void segmentsChanged();

private:
    void load();
    QString defaultStoragePath() const;

    QVector<SegmentCatalogEntry> m_segments;
    QString m_storagePath;
    QString m_scopeId{QStringLiteral("default")};
    mutable ScopedCatalogStore m_backend;
};
