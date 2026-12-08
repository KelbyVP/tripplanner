#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

#include <memory>

/// Scoped WAL-mode SQLite table backing client catalog stores
/// (`TripCatalogStore`, `SegmentCatalogStore`, `DayEventStore`).
///
/// Isolates rows by `(scope, catalog, item_id)` while preserving insertion
/// order, and automatically imports legacy JSON fixture files once per path.
class ScopedCatalogStore
{
public:
    ScopedCatalogStore(const QString &catalogName, const QString &legacyArrayKey);
    ~ScopedCatalogStore();

    ScopedCatalogStore(const ScopedCatalogStore &) = delete;
    ScopedCatalogStore &operator=(const ScopedCatalogStore &) = delete;

    void configure(const QString &storagePath, const QString &scopeId);

    QString scopeId() const;
    QString databasePath() const;
    QString journalMode();

    QVector<QJsonObject> loadAll();
    bool upsert(const QString &itemId, const QJsonObject &payload);
    bool remove(const QString &itemId);
    bool clearScope();

    QString metaValue(const QString &key, bool *found = nullptr);
    bool setMetaValue(const QString &key, const QString &value);
    bool clearMeta();

    static QString normalizeScopeId(const QString &scopeId);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
