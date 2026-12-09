#include "store/ScopedCatalogStore.h"

#include "JsonFileStore.h"
#include "store/SqliteConnection.h"

#include <QDateTime>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSqlQuery>
#include <QVariant>

struct ScopedCatalogStore::Impl
{
    QString catalog;
    QString legacyArrayKey;
    QString requestedPath;
    QString scopeId{QStringLiteral("default")};
    SqliteConnection::PathResolution resolution;
    SqliteConnection conn;
    bool initialized = false;

    bool hasFilesOnDisk() const
    {
        return (!resolution.dbPath.isEmpty() && QFileInfo::exists(resolution.dbPath))
               || (!resolution.legacyJsonPath.isEmpty()
                   && QFileInfo::exists(resolution.legacyJsonPath));
    }

    bool upsertRow(const QString &targetScope, const QString &itemId, const QJsonObject &obj)
    {
        QSqlQuery q(conn.database());
        q.prepare(QStringLiteral(
            "INSERT INTO catalog_entries(scope, catalog, item_id, payload_json) "
            "VALUES (?, ?, ?, ?) "
            "ON CONFLICT(scope, catalog, item_id) "
            "DO UPDATE SET payload_json = excluded.payload_json;"));
        q.addBindValue(targetScope);
        q.addBindValue(catalog);
        q.addBindValue(itemId);
        q.addBindValue(QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
        return q.exec();
    }

    /// Rows imported while nobody was signed in live under the anonymous
    /// "default" scope. Once ServerSession supplies the user id, that scope is
    /// no longer queried, so adopt the legacy rows into the active scope when
    /// it has none of its own. The migration key cannot do this alone: it was
    /// written during the earlier default-scope load, so the import will not
    /// run again.
    bool promoteDefaultScopeRows()
    {
        if (scopeId == QLatin1String("default"))
            return true;

        QSqlQuery currentRows(conn.database());
        currentRows.prepare(QStringLiteral(
            "SELECT COUNT(*) FROM catalog_entries WHERE scope = ? AND catalog = ?;"));
        currentRows.addBindValue(scopeId);
        currentRows.addBindValue(catalog);
        if (!currentRows.exec() || !currentRows.next())
            return false;
        if (currentRows.value(0).toInt() > 0)
            return true;

        QSqlQuery defaultRows(conn.database());
        defaultRows.prepare(QStringLiteral(
            "SELECT COUNT(*) FROM catalog_entries WHERE scope = 'default' AND catalog = ?;"));
        defaultRows.addBindValue(catalog);
        if (!defaultRows.exec() || !defaultRows.next())
            return false;
        if (defaultRows.value(0).toInt() == 0)
            return true;

        QSqlQuery moveRows(conn.database());
        moveRows.prepare(QStringLiteral(
            "UPDATE catalog_entries SET scope = ? WHERE scope = 'default' AND catalog = ?;"));
        moveRows.addBindValue(scopeId);
        moveRows.addBindValue(catalog);
        if (!moveRows.exec())
            return false;

        // last_trip_id and any other per-catalog meta belongs with the rows.
        QSqlQuery moveMeta(conn.database());
        moveMeta.prepare(QStringLiteral(
            "INSERT OR IGNORE INTO catalog_meta(scope, catalog, meta_key, meta_value) "
            "SELECT ?, catalog, meta_key, meta_value FROM catalog_meta "
            "WHERE scope = 'default' AND catalog = ?;"));
        moveMeta.addBindValue(scopeId);
        moveMeta.addBindValue(catalog);
        if (!moveMeta.exec())
            return false;

        QSqlQuery dropDefaultMeta(conn.database());
        dropDefaultMeta.prepare(QStringLiteral(
            "DELETE FROM catalog_meta WHERE scope = 'default' AND catalog = ?;"));
        dropDefaultMeta.addBindValue(catalog);
        return dropDefaultMeta.exec();
    }

    bool ensureReady()
    {
        if (requestedPath.isEmpty() || resolution.blockedByDirectory || !conn.ensureOpen().ok())
            return false;
        if (initialized)
            return true;

        if (!conn.beginImmediate())
            return false;

        if (!conn.execSql(QStringLiteral(
                "CREATE TABLE IF NOT EXISTS catalog_entries ("
                "seq INTEGER PRIMARY KEY AUTOINCREMENT, scope TEXT NOT NULL, "
                "catalog TEXT NOT NULL, item_id TEXT NOT NULL, payload_json TEXT NOT NULL, "
                "UNIQUE(scope, catalog, item_id));"))
            || !conn.execSql(QStringLiteral(
                "CREATE INDEX IF NOT EXISTS idx_catalog_scope_seq "
                "ON catalog_entries(scope, catalog, seq);"))
            || !conn.execSql(QStringLiteral(
                "CREATE TABLE IF NOT EXISTS catalog_meta ("
                "scope TEXT NOT NULL, catalog TEXT NOT NULL, meta_key TEXT NOT NULL, "
                "meta_value TEXT NOT NULL, PRIMARY KEY(scope, catalog, meta_key));"))
            || !conn.execSql(QStringLiteral(
                "CREATE TABLE IF NOT EXISTS _tp_migrations ("
                "migration_key TEXT PRIMARY KEY, migrated_at INTEGER NOT NULL);"))) {
            conn.rollback();
            return false;
        }

        if (!resolution.legacyJsonPath.isEmpty() && QFileInfo::exists(resolution.legacyJsonPath)) {
            const QString migKey = catalog + QLatin1Char('/') + resolution.legacyJsonPath;
            QSqlQuery check(conn.database());
            check.prepare(
                QStringLiteral("SELECT 1 FROM _tp_migrations WHERE migration_key = ?;"));
            check.addBindValue(migKey);
            if (!check.exec()) {
                conn.rollback();
                return false;
            }
            if (!check.next()) {
                QJsonObject doc;
                if (!JsonFileStore::read(resolution.legacyJsonPath, &doc)) {
                    // A failed read is not a completed migration: leave the
                    // store uninitialised so the next load retries, and do
                    // not write the migration key.
                    conn.rollback();
                    return false;
                }
                for (const QJsonValue &v : doc.value(legacyArrayKey).toArray()) {
                    const QJsonObject obj = v.toObject();
                    const QString id = obj.value(QStringLiteral("id")).toString();
                    if (!id.isEmpty() && !upsertRow(scopeId, id, obj)) {
                        conn.rollback();
                        return false;
                    }
                }
                QSqlQuery mark(conn.database());
                mark.prepare(QStringLiteral(
                    "INSERT INTO _tp_migrations(migration_key, migrated_at) VALUES (?, ?);"));
                mark.addBindValue(migKey);
                mark.addBindValue(QDateTime::currentMSecsSinceEpoch());
                if (!mark.exec()) {
                    conn.rollback();
                    return false;
                }
            }
        }

        if (!promoteDefaultScopeRows()) {
            conn.rollback();
            return false;
        }

        if (!conn.commit()) {
            conn.rollback();
            return false;
        }
        initialized = true;
        return true;
    }
};

QString ScopedCatalogStore::normalizeScopeId(const QString &scopeId)
{
    const QString t = scopeId.trimmed();
    return t.isEmpty() ? QStringLiteral("default") : t;
}

ScopedCatalogStore::ScopedCatalogStore(const QString &catalogName, const QString &legacyArrayKey)
    : m_impl(std::make_unique<Impl>())
{
    m_impl->catalog = catalogName;
    m_impl->legacyArrayKey = legacyArrayKey;
}

ScopedCatalogStore::~ScopedCatalogStore() = default;

void ScopedCatalogStore::configure(const QString &storagePath, const QString &scopeId)
{
    if (m_impl->requestedPath != storagePath) {
        m_impl->conn.close();
        m_impl->initialized = false;
        m_impl->requestedPath = storagePath;
        m_impl->resolution = SqliteConnection::resolveStoragePath(storagePath);
        m_impl->conn.setDatabasePath(m_impl->resolution.dbPath);
    }
    const QString normalizedScope = normalizeScopeId(scopeId);
    if (m_impl->scopeId != normalizedScope)
        m_impl->initialized = false;
    m_impl->scopeId = normalizedScope;
}

QString ScopedCatalogStore::scopeId() const { return m_impl->scopeId; }
QString ScopedCatalogStore::databasePath() const { return m_impl->resolution.dbPath; }

QString ScopedCatalogStore::journalMode()
{
    return m_impl->ensureReady() ? m_impl->conn.journalMode() : QString();
}

QVector<QJsonObject> ScopedCatalogStore::loadAll()
{
    QVector<QJsonObject> rows;
    if (!m_impl->hasFilesOnDisk() || !m_impl->ensureReady())
        return rows;
    QSqlQuery q(m_impl->conn.database());
    q.prepare(QStringLiteral(
        "SELECT payload_json FROM catalog_entries "
        "WHERE scope = ? AND catalog = ? ORDER BY seq ASC;"));
    q.addBindValue(m_impl->scopeId);
    q.addBindValue(m_impl->catalog);
    if (!q.exec())
        return rows;
    while (q.next()) {
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(q.value(0).toString().toUtf8(), &err);
        if (err.error == QJsonParseError::NoError && doc.isObject())
            rows.append(doc.object());
    }
    return rows;
}

bool ScopedCatalogStore::upsert(const QString &itemId, const QJsonObject &payload)
{
    return !itemId.isEmpty() && m_impl->ensureReady()
           && m_impl->upsertRow(m_impl->scopeId, itemId, payload);
}

bool ScopedCatalogStore::remove(const QString &itemId)
{
    if (itemId.isEmpty() || !m_impl->ensureReady())
        return false;
    QSqlQuery q(m_impl->conn.database());
    q.prepare(QStringLiteral(
        "DELETE FROM catalog_entries WHERE scope = ? AND catalog = ? AND item_id = ?;"));
    q.addBindValue(m_impl->scopeId);
    q.addBindValue(m_impl->catalog);
    q.addBindValue(itemId);
    return q.exec() && q.numRowsAffected() > 0;
}

bool ScopedCatalogStore::clearScope()
{
    if (!m_impl->ensureReady())
        return false;
    QSqlQuery q(m_impl->conn.database());
    q.prepare(QStringLiteral("DELETE FROM catalog_entries WHERE scope = ? AND catalog = ?;"));
    q.addBindValue(m_impl->scopeId);
    q.addBindValue(m_impl->catalog);
    return q.exec();
}

QString ScopedCatalogStore::metaValue(const QString &key, bool *found)
{
    if (found)
        *found = false;
    if (key.isEmpty() || !m_impl->hasFilesOnDisk() || !m_impl->ensureReady())
        return QString();
    QSqlQuery q(m_impl->conn.database());
    q.prepare(QStringLiteral(
        "SELECT meta_value FROM catalog_meta "
        "WHERE scope = ? AND catalog = ? AND meta_key = ?;"));
    q.addBindValue(m_impl->scopeId);
    q.addBindValue(m_impl->catalog);
    q.addBindValue(key);
    if (!q.exec() || !q.next())
        return QString();
    if (found)
        *found = true;
    return q.value(0).toString();
}

bool ScopedCatalogStore::setMetaValue(const QString &key, const QString &value)
{
    if (key.isEmpty() || !m_impl->ensureReady())
        return false;
    QSqlQuery q(m_impl->conn.database());
    q.prepare(QStringLiteral(
        "INSERT INTO catalog_meta(scope, catalog, meta_key, meta_value) VALUES (?, ?, ?, ?) "
        "ON CONFLICT(scope, catalog, meta_key) DO UPDATE SET meta_value = excluded.meta_value;"));
    q.addBindValue(m_impl->scopeId);
    q.addBindValue(m_impl->catalog);
    q.addBindValue(key);
    q.addBindValue(value);
    return q.exec();
}

bool ScopedCatalogStore::clearMeta()
{
    if (!m_impl->ensureReady())
        return false;
    QSqlQuery q(m_impl->conn.database());
    q.prepare(QStringLiteral("DELETE FROM catalog_meta WHERE scope = ? AND catalog = ?;"));
    q.addBindValue(m_impl->scopeId);
    q.addBindValue(m_impl->catalog);
    return q.exec();
}
