#include "store/SqliteKeyValueStore.h"

#include "JsonFileStore.h"

#include <QDateTime>
#include <QFileInfo>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {

QString normScope(const QString &s)
{
    const QString t = s.trimmed();
    return t.isEmpty() ? QStringLiteral("default") : t;
}

} // namespace

SqliteKeyValueStore::SqliteKeyValueStore(const QString &path, const QString &scopeId)
    : m_scopeId(normScope(scopeId))
{
    setStoragePath(path);
}

void SqliteKeyValueStore::setStoragePath(const QString &path)
{
    m_conn.close();
    m_initialized = false;
    m_path = path;
    m_resolution = SqliteConnection::resolveStoragePath(path);
    m_conn.setDatabasePath(m_resolution.dbPath);
}

void SqliteKeyValueStore::setScopeId(const QString &scopeId)
{
    m_scopeId = normScope(scopeId);
}

QString SqliteKeyValueStore::journalMode()
{
    return ensureReady().ok() ? m_conn.journalMode() : QString();
}

kvp::Result<void> SqliteKeyValueStore::ensureReady()
{
    if (m_path.isEmpty() || m_resolution.blockedByDirectory)
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, m_path);

    const kvp::Result<void> opened = m_conn.ensureOpen();
    if (!opened.ok()) {
        return kvp::Result<void>::failure(opened.error().code,
                                          m_path + QLatin1Char(' ') + opened.error().message);
    }
    if (m_initialized)
        return kvp::Result<void>::success();

    QString err;
    if (!m_conn.beginImmediate(&err))
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, err);

    if (!m_conn.execSql(
            QStringLiteral("CREATE TABLE IF NOT EXISTS kv_entries ("
                           "scope TEXT NOT NULL, k TEXT NOT NULL, v TEXT NOT NULL, "
                           "PRIMARY KEY(scope, k));"),
            &err)
        || !m_conn.execSql(
            QStringLiteral("CREATE TABLE IF NOT EXISTS _tp_migrations ("
                           "migration_key TEXT PRIMARY KEY, migrated_at INTEGER NOT NULL);"),
            &err)) {
        m_conn.rollback();
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, err);
    }

    if (!m_resolution.legacyJsonPath.isEmpty() && QFileInfo::exists(m_resolution.legacyJsonPath)) {
        const QString migKey = QStringLiteral("kv:") + m_resolution.legacyJsonPath;
        QSqlQuery check(m_conn.database());
        check.prepare(QStringLiteral("SELECT 1 FROM _tp_migrations WHERE migration_key = ?;"));
        check.addBindValue(migKey);
        if (!check.exec()) {
            m_conn.rollback();
            return kvp::Result<void>::failure(kvp::ErrorCode::Database, check.lastError().text());
        }
        if (!check.next()) {
            QJsonObject doc;
            if (!JsonFileStore::read(m_resolution.legacyJsonPath, &doc)) {
                m_conn.rollback();
                return kvp::Result<void>::failure(kvp::ErrorCode::Parse,
                                                  m_resolution.legacyJsonPath);
            }
            for (auto it = doc.constBegin(); it != doc.constEnd(); ++it) {
                if (it.key().isEmpty() || !it.value().isString())
                    continue;
                QSqlQuery ins(m_conn.database());
                ins.prepare(QStringLiteral(
                    "INSERT INTO kv_entries(scope, k, v) VALUES (?, ?, ?) "
                    "ON CONFLICT(scope, k) DO UPDATE SET v = excluded.v;"));
                ins.addBindValue(m_scopeId);
                ins.addBindValue(it.key());
                ins.addBindValue(it.value().toString());
                if (!ins.exec()) {
                    m_conn.rollback();
                    return kvp::Result<void>::failure(kvp::ErrorCode::Database,
                                                      ins.lastError().text());
                }
            }
            QSqlQuery mark(m_conn.database());
            mark.prepare(QStringLiteral(
                "INSERT INTO _tp_migrations(migration_key, migrated_at) VALUES (?, ?);"));
            mark.addBindValue(migKey);
            mark.addBindValue(QDateTime::currentMSecsSinceEpoch());
            if (!mark.exec()) {
                m_conn.rollback();
                return kvp::Result<void>::failure(kvp::ErrorCode::Database, mark.lastError().text());
            }
        }
    }

    if (!m_conn.commit(&err)) {
        m_conn.rollback();
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, err);
    }
    m_initialized = true;
    return kvp::Result<void>::success();
}

kvp::Result<QString> SqliteKeyValueStore::value(const QString &key)
{
    const kvp::Result<void> ready = ensureReady();
    if (!ready.ok())
        return kvp::Result<QString>::failure(ready.error());
    if (key.isEmpty())
        return kvp::Result<QString>::failure(kvp::ErrorCode::NotFound, QStringLiteral("empty key"));

    QSqlQuery q(m_conn.database());
    q.prepare(QStringLiteral("SELECT v FROM kv_entries WHERE scope = ? AND k = ?;"));
    q.addBindValue(m_scopeId);
    q.addBindValue(key);
    if (!q.exec())
        return kvp::Result<QString>::failure(kvp::ErrorCode::Database, q.lastError().text());
    if (!q.next()) {
        return kvp::Result<QString>::failure(kvp::ErrorCode::NotFound,
                                             QStringLiteral("no value stored under ") + key);
    }
    return kvp::Result<QString>::success(q.value(0).toString());
}

kvp::Result<void> SqliteKeyValueStore::setValue(const QString &key, const QString &val)
{
    if (key.isEmpty())
        return kvp::Result<void>::failure(kvp::ErrorCode::NotFound, QStringLiteral("empty key"));
    const kvp::Result<void> ready = ensureReady();
    if (!ready.ok())
        return ready;

    QSqlQuery q(m_conn.database());
    q.prepare(QStringLiteral(
        "INSERT INTO kv_entries(scope, k, v) VALUES (?, ?, ?) "
        "ON CONFLICT(scope, k) DO UPDATE SET v = excluded.v;"));
    q.addBindValue(m_scopeId);
    q.addBindValue(key);
    q.addBindValue(val);
    if (!q.exec())
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, q.lastError().text());
    return kvp::Result<void>::success();
}

kvp::Result<void> SqliteKeyValueStore::remove(const QString &key)
{
    if (key.isEmpty())
        return kvp::Result<void>::failure(kvp::ErrorCode::NotFound, QStringLiteral("empty key"));
    const kvp::Result<void> ready = ensureReady();
    if (!ready.ok())
        return ready;

    QSqlQuery q(m_conn.database());
    q.prepare(QStringLiteral("DELETE FROM kv_entries WHERE scope = ? AND k = ?;"));
    q.addBindValue(m_scopeId);
    q.addBindValue(key);
    if (!q.exec())
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, q.lastError().text());
    if (q.numRowsAffected() == 0)
        return kvp::Result<void>::failure(kvp::ErrorCode::NotFound, key);
    return kvp::Result<void>::success();
}

kvp::Result<void> SqliteKeyValueStore::clearScope()
{
    const kvp::Result<void> ready = ensureReady();
    if (!ready.ok())
        return ready;
    QSqlQuery q(m_conn.database());
    q.prepare(QStringLiteral("DELETE FROM kv_entries WHERE scope = ?;"));
    q.addBindValue(m_scopeId);
    return q.exec() ? kvp::Result<void>::success()
                    : kvp::Result<void>::failure(kvp::ErrorCode::Database, q.lastError().text());
}
