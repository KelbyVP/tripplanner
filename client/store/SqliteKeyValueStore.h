#pragma once

#include "store/SqliteConnection.h"

#include <kvp/core/result.h>
#include <kvp/store/keyvaluestore.h>

#include <QString>

/// Scoped WAL-mode SQLite implementation of kvp::store::IKeyValueStore.
///
/// Backed by `kv_entries(scope TEXT, k TEXT, v TEXT, PRIMARY KEY(scope, k))`.
/// Refuses every call when `path` is empty without touching the filesystem, and
/// performs a one-time transactional import when a legacy JSON object file
/// exists at `path` (or sibling `.json`).
class SqliteKeyValueStore final : public kvp::store::IKeyValueStore
{
public:
    explicit SqliteKeyValueStore(const QString &path,
                                 const QString &scopeId = QStringLiteral("default"));
    ~SqliteKeyValueStore() override = default;

    SqliteKeyValueStore(const SqliteKeyValueStore &) = delete;
    SqliteKeyValueStore &operator=(const SqliteKeyValueStore &) = delete;

    void setStoragePath(const QString &path);
    QString storagePath() const { return m_path; }
    QString databasePath() const { return m_resolution.dbPath; }

    void setScopeId(const QString &scopeId);
    QString scopeId() const { return m_scopeId; }

    QString journalMode();

    kvp::Result<QString> value(const QString &key) override;
    kvp::Result<void> setValue(const QString &key, const QString &value) override;
    kvp::Result<void> remove(const QString &key);
    kvp::Result<void> clearScope();

private:
    kvp::Result<void> ensureReady();

    QString m_path;
    QString m_scopeId;
    SqliteConnection::PathResolution m_resolution;
    SqliteConnection m_conn;
    bool m_initialized = false;
};
