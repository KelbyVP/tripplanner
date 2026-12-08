#pragma once

#include "store/DeviceSchema.h"
#include "store/SqliteRecordStore.h"

#include <kvp/store/recordstore.h>

#include <QString>

#include <optional>

/// Device-local durable record store over `DeviceSchema::Provider`.
/// Supports legacy per-collection JSON files (used by last-good artwork/day/leaveby
/// caches) and WAL-mode SQLite (`Backend::Sqlite`, used by sync queue persistence).
class DeviceStore
{
public:
    enum class Backend {
        JsonFiles,
        Sqlite,
    };

    explicit DeviceStore(const QString &root, Backend backend = Backend::JsonFiles);

    DeviceStore(const DeviceStore &) = delete;
    DeviceStore &operator=(const DeviceStore &) = delete;

    Backend backend() const { return m_backend; }
    void setRoot(const QString &root);

    QString root() const;
    QString databasePath() const;
    QString pathFor(const QString &collection) const;

    kvp::store::IRecordStore &records();
    const kvp::store::IRecordStore &records() const;

private:
    void rebuild();

    QString m_root;
    Backend m_backend;
    DeviceSchema::Provider m_schema;
    std::optional<kvp::store::FileRecordStore> m_fileStore;
    std::optional<SqliteRecordStore> m_sqliteStore;
};
