#include "store/SqliteRecordStore.h"

#include <kvp/core/atomicfile.h>

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

#include <utility>

namespace {

kvp::Error makeError(kvp::ErrorCode code, const QString &msg)
{
    return kvp::Error{code, msg, -1, {}};
}

QString cleanRoot(const QString &root)
{
    return root.isEmpty() ? QString() : QDir::cleanPath(QFileInfo(root).absoluteFilePath());
}

} // namespace

SqliteRecordStore::SqliteRecordStore(QString root, const kvp::store::SchemaProvider &schema)
    : m_root(cleanRoot(root))
    , m_schema(schema)
    , m_conn(databasePath())
{
}

QString SqliteRecordStore::databasePath() const
{
    return m_root.isEmpty() ? QString()
                            : QDir(m_root).filePath(QStringLiteral("device_store.sqlite"));
}

QString SqliteRecordStore::pathFor(const QString &) const
{
    return databasePath();
}

QString SqliteRecordStore::legacyPathFor(const QString &collection) const
{
    return m_root.isEmpty() ? QString()
                            : QDir(m_root).filePath(collection + QStringLiteral(".json"));
}

QString SqliteRecordStore::journalMode() const
{
    return ensureReady().ok() ? m_conn.journalMode() : QString();
}

int SqliteRecordStore::busyTimeout() const
{
    return ensureReady().ok() ? m_conn.busyTimeout() : -1;
}

bool SqliteRecordStore::foreignKeysEnabled() const
{
    return ensureReady().ok() && m_conn.foreignKeysEnabled();
}

kvp::Result<kvp::store::CollectionSchema> SqliteRecordStore::schemaFor(
    const QString &collection) const
{
    if (m_root.isEmpty()) {
        return kvp::Result<kvp::store::CollectionSchema>::failure(
            kvp::ErrorCode::Database,
            QStringLiteral("this store has no root directory, so it holds nothing"));
    }
    const std::optional<kvp::store::CollectionSchema> found = m_schema.schemaFor(collection);
    if (!found.has_value()) {
        return kvp::Result<kvp::store::CollectionSchema>::failure(
            kvp::ErrorCode::Parse,
            QStringLiteral("collection %1 is not declared by the schema provider").arg(collection));
    }
    const QStringList wrong = kvp::store::validateSchema(*found);
    if (!wrong.isEmpty()) {
        return kvp::Result<kvp::store::CollectionSchema>::failure(
            kvp::ErrorCode::Parse,
            QStringLiteral("the schema for %1 is not usable: %2")
                .arg(collection, wrong.join(QStringLiteral("; "))));
    }
    return kvp::Result<kvp::store::CollectionSchema>::success(*found);
}

kvp::Result<QVector<QJsonObject>> SqliteRecordStore::parseLegacyFile(
    const kvp::store::CollectionSchema &schema,
    const QString &legacyPath,
    const QByteArray &bytes) const
{
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return kvp::Result<QVector<QJsonObject>>::failure(
            kvp::ErrorCode::Parse, QStringLiteral("%1 is not a JSON object").arg(legacyPath));
    }
    const QJsonValue recordsVal = doc.object().value(QStringLiteral("records"));
    if (!recordsVal.isArray()) {
        return kvp::Result<QVector<QJsonObject>>::failure(
            kvp::ErrorCode::Parse, QStringLiteral("%1 has no records array").arg(legacyPath));
    }
    const QJsonArray arr = recordsVal.toArray();
    QVector<QJsonObject> rows;
    rows.reserve(arr.size());
    for (const QJsonValue &val : arr) {
        if (!val.isObject()) {
            return kvp::Result<QVector<QJsonObject>>::failure(
                kvp::ErrorCode::Parse,
                QStringLiteral("%1 holds something that is not a record").arg(legacyPath));
        }
        const QJsonObject obj = val.toObject();
        const QStringList wrong = kvp::store::validateRecord(schema, obj);
        if (!wrong.isEmpty()) {
            return kvp::Result<QVector<QJsonObject>>::failure(
                kvp::ErrorCode::Parse,
                QStringLiteral("legacy record refused in %1: %2")
                    .arg(legacyPath, wrong.join(QStringLiteral("; "))));
        }
        rows.append(obj);
    }
    return kvp::Result<QVector<QJsonObject>>::success(rows);
}

kvp::Result<void> SqliteRecordStore::ensureReady() const
{
    if (m_root.isEmpty()) {
        return kvp::Result<void>::failure(
            kvp::ErrorCode::Database,
            QStringLiteral("this store has no root directory, so it holds nothing"));
    }
    const kvp::Result<void> opened = m_conn.ensureOpen();
    if (!opened.ok())
        return opened;
    if (m_initialized)
        return kvp::Result<void>::success();

    const bool ownTx = (m_txDepth == 0);
    QString err;
    if (ownTx && !m_conn.beginImmediate(&err))
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, err);

    const auto fail = [&](kvp::Error e) {
        if (ownTx)
            m_conn.rollback();
        return kvp::Result<void>::failure(std::move(e));
    };

    if (!m_conn.execSql(
            QStringLiteral("CREATE TABLE IF NOT EXISTS records ("
                           "seq INTEGER PRIMARY KEY AUTOINCREMENT, "
                           "collection TEXT NOT NULL, "
                           "record_key TEXT NOT NULL, "
                           "payload_json TEXT NOT NULL, "
                           "UNIQUE(collection, record_key));"),
            &err)
        || !m_conn.execSql(
            QStringLiteral("CREATE INDEX IF NOT EXISTS idx_records_collection_seq "
                           "ON records(collection, seq);"),
            &err)
        || !m_conn.execSql(
            QStringLiteral("CREATE TABLE IF NOT EXISTS _tp_migrations ("
                           "collection TEXT PRIMARY KEY, "
                           "migrated_at INTEGER NOT NULL);"),
            &err)) {
        return fail(makeError(kvp::ErrorCode::Database, err));
    }

    QSet<QString> migrated;
    {
        QSqlQuery q(m_conn.database());
        if (!q.exec(QStringLiteral("SELECT collection FROM _tp_migrations;")))
            return fail(makeError(kvp::ErrorCode::Database, q.lastError().text()));
        while (q.next())
            migrated.insert(q.value(0).toString());
    }

    for (const QString &col : m_schema.collections()) {
        if (migrated.contains(col))
            continue;
        const QString legacyPath = legacyPathFor(col);
        QByteArray bytes;
        if (!kvp::ReadFileWithScratchFallback(legacyPath, &bytes)) {
            if (QFileInfo::exists(legacyPath)) {
                return fail(makeError(kvp::ErrorCode::Parse,
                                      QStringLiteral("%1 could not be read").arg(legacyPath)));
            }
            continue;
        }
        const kvp::Result<kvp::store::CollectionSchema> cs = schemaFor(col);
        if (!cs.ok())
            return fail(cs.error());
        const kvp::Result<QVector<QJsonObject>> parsed =
            parseLegacyFile(cs.value(), legacyPath, bytes);
        if (!parsed.ok())
            return fail(parsed.error());
        for (const QJsonObject &row : parsed.value()) {
            const kvp::Result<void> r =
                upsertRow(col, kvp::store::recordKey(cs.value(), row), row);
            if (!r.ok())
                return fail(r.error());
        }
        const kvp::Result<void> m = markMigrated(col);
        if (!m.ok())
            return fail(m.error());
    }

    if (ownTx && !m_conn.commit(&err))
        return fail(makeError(kvp::ErrorCode::Database, err));

    m_initialized = true;
    return kvp::Result<void>::success();
}

kvp::Result<void> SqliteRecordStore::upsertRow(const QString &collection,
                                               const QString &key,
                                               const QJsonObject &record) const
{
    QSqlQuery q(m_conn.database());
    q.prepare(QStringLiteral(
        "INSERT INTO records(collection, record_key, payload_json) VALUES (?, ?, ?) "
        "ON CONFLICT(collection, record_key) DO UPDATE SET payload_json = excluded.payload_json;"));
    q.addBindValue(collection);
    q.addBindValue(key);
    q.addBindValue(QString::fromUtf8(QJsonDocument(record).toJson(QJsonDocument::Compact)));
    if (!q.exec())
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, q.lastError().text());
    return kvp::Result<void>::success();
}

kvp::Result<void> SqliteRecordStore::removeRow(const QString &collection,
                                               const QString &key) const
{
    QSqlQuery q(m_conn.database());
    q.prepare(QStringLiteral("DELETE FROM records WHERE collection = ? AND record_key = ?;"));
    q.addBindValue(collection);
    q.addBindValue(key);
    if (!q.exec())
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, q.lastError().text());
    if (q.numRowsAffected() == 0) {
        return kvp::Result<void>::failure(
            kvp::ErrorCode::NotFound,
            QStringLiteral("%1 holds no record %2").arg(collection, key));
    }
    return kvp::Result<void>::success();
}

kvp::Result<void> SqliteRecordStore::markMigrated(const QString &collection) const
{
    QSqlQuery q(m_conn.database());
    q.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO _tp_migrations(collection, migrated_at) VALUES (?, ?);"));
    q.addBindValue(collection);
    q.addBindValue(QDateTime::currentMSecsSinceEpoch());
    if (!q.exec())
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, q.lastError().text());
    return kvp::Result<void>::success();
}

kvp::Result<void> SqliteRecordStore::put(const QString &collection, const QJsonObject &record)
{
    return upsert(collection, record);
}

kvp::Result<void> SqliteRecordStore::upsert(const QString &collection, const QJsonObject &record)
{
    const kvp::Result<kvp::store::CollectionSchema> schema = schemaFor(collection);
    if (!schema.ok())
        return kvp::Result<void>::failure(schema.error());
    const QStringList wrong = kvp::store::validateRecord(schema.value(), record);
    if (!wrong.isEmpty()) {
        return kvp::Result<void>::failure(
            kvp::ErrorCode::Parse,
            QStringLiteral("record refused: %1").arg(wrong.join(QStringLiteral("; "))));
    }
    kvp::store::WriteBatch batch;
    batch.put(collection, record);
    return apply(batch);
}

kvp::Result<void> SqliteRecordStore::upsertAll(const QVector<kvp::store::RecordWrite> &writes)
{
    if (writes.isEmpty())
        return kvp::Result<void>::success();
    QHash<QString, kvp::store::CollectionSchema> schemas;
    for (const kvp::store::RecordWrite &w : writes) {
        if (!schemas.contains(w.collection)) {
            const kvp::Result<kvp::store::CollectionSchema> found = schemaFor(w.collection);
            if (!found.ok())
                return kvp::Result<void>::failure(found.error());
            schemas.insert(w.collection, found.value());
        }
        const QStringList wrong = kvp::store::validateRecord(schemas.value(w.collection), w.record);
        if (!wrong.isEmpty()) {
            return kvp::Result<void>::failure(
                kvp::ErrorCode::Parse,
                QStringLiteral("record refused: %1").arg(wrong.join(QStringLiteral("; "))));
        }
    }
    kvp::store::WriteBatch batch;
    for (const kvp::store::RecordWrite &w : writes)
        batch.put(w.collection, w.record);
    return apply(batch);
}

kvp::Result<void> SqliteRecordStore::remove(const QString &collection, const QString &key)
{
    const kvp::Result<kvp::store::CollectionSchema> schema = schemaFor(collection);
    if (!schema.ok())
        return kvp::Result<void>::failure(schema.error());
    kvp::store::WriteBatch batch;
    batch.remove(collection, key);
    return apply(batch);
}

kvp::Result<void> SqliteRecordStore::apply(const kvp::store::WriteBatch &batch)
{
    if (m_root.isEmpty()) {
        return kvp::Result<void>::failure(
            kvp::ErrorCode::Database,
            QStringLiteral("this store has no root directory, so it holds nothing"));
    }
    if (batch.isEmpty())
        return kvp::Result<void>::success();

    const kvp::Result<void> ready = ensureReady();
    if (!ready.ok())
        return ready;

    const bool ownTx = (m_txDepth == 0);
    const QString sp = QStringLiteral("tp_sp_%1").arg(++m_savepointSeq);
    QString err;
    if (ownTx ? !m_conn.beginImmediate(&err)
              : !m_conn.execSql(QStringLiteral("SAVEPOINT %1;").arg(sp), &err)) {
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, err);
    }

    const auto abortTx = [&](kvp::Error e) {
        if (ownTx) {
            m_conn.rollback();
        } else {
            m_conn.execSql(QStringLiteral("ROLLBACK TO SAVEPOINT %1;").arg(sp));
            m_conn.execSql(QStringLiteral("RELEASE SAVEPOINT %1;").arg(sp));
        }
        return kvp::Result<void>::failure(std::move(e));
    };

    QHash<QString, kvp::store::CollectionSchema> schemas;
    QSet<QString> touched;
    for (const kvp::store::WriteBatch::Operation &op : batch.operations()) {
        if (!schemas.contains(op.collection)) {
            const kvp::Result<kvp::store::CollectionSchema> found = schemaFor(op.collection);
            if (!found.ok())
                return abortTx(found.error());
            schemas.insert(op.collection, found.value());
        }
        const kvp::store::CollectionSchema &cs = schemas.value(op.collection);
        if (op.kind == kvp::store::WriteBatch::Operation::Kind::Put) {
            const QStringList wrong = kvp::store::validateRecord(cs, op.record);
            if (!wrong.isEmpty()) {
                return abortTx(makeError(
                    kvp::ErrorCode::Parse,
                    QStringLiteral("record refused: %1").arg(wrong.join(QStringLiteral("; ")))));
            }
            const kvp::Result<void> r =
                upsertRow(op.collection, kvp::store::recordKey(cs, op.record), op.record);
            if (!r.ok())
                return abortTx(r.error());
        } else {
            const kvp::Result<void> r = removeRow(op.collection, op.key);
            if (!r.ok())
                return abortTx(r.error());
        }
        touched.insert(op.collection);
    }

    for (const QString &col : touched) {
        const kvp::Result<void> m = markMigrated(col);
        if (!m.ok())
            return abortTx(m.error());
    }

    if (ownTx ? !m_conn.commit(&err)
              : !m_conn.execSql(QStringLiteral("RELEASE SAVEPOINT %1;").arg(sp), &err)) {
        return abortTx(makeError(kvp::ErrorCode::Database, err));
    }
    return kvp::Result<void>::success();
}

kvp::Result<QJsonObject> SqliteRecordStore::get(const QString &collection,
                                                const QString &key) const
{
    const kvp::Result<kvp::store::CollectionSchema> schema = schemaFor(collection);
    if (!schema.ok())
        return kvp::Result<QJsonObject>::failure(schema.error());
    const kvp::Result<void> ready = ensureReady();
    if (!ready.ok())
        return kvp::Result<QJsonObject>::failure(ready.error());

    QSqlQuery q(m_conn.database());
    q.prepare(QStringLiteral(
        "SELECT payload_json FROM records WHERE collection = ? AND record_key = ?;"));
    q.addBindValue(collection);
    q.addBindValue(key);
    if (!q.exec())
        return kvp::Result<QJsonObject>::failure(kvp::ErrorCode::Database, q.lastError().text());
    if (!q.next()) {
        return kvp::Result<QJsonObject>::failure(
            kvp::ErrorCode::NotFound,
            QStringLiteral("%1 holds no record %2").arg(collection, key));
    }

    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(q.value(0).toString().toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return kvp::Result<QJsonObject>::failure(
            kvp::ErrorCode::Parse, QStringLiteral("corrupt record in ") + collection);
    }
    return kvp::Result<QJsonObject>::success(doc.object());
}

kvp::Result<QVector<QJsonObject>> SqliteRecordStore::list(const QString &collection) const
{
    const kvp::Result<kvp::store::CollectionSchema> schema = schemaFor(collection);
    if (!schema.ok())
        return kvp::Result<QVector<QJsonObject>>::failure(schema.error());
    const kvp::Result<void> ready = ensureReady();
    if (!ready.ok())
        return kvp::Result<QVector<QJsonObject>>::failure(ready.error());

    QSqlQuery q(m_conn.database());
    q.prepare(QStringLiteral(
        "SELECT payload_json FROM records WHERE collection = ? ORDER BY seq ASC;"));
    q.addBindValue(collection);
    if (!q.exec()) {
        return kvp::Result<QVector<QJsonObject>>::failure(kvp::ErrorCode::Database,
                                                           q.lastError().text());
    }

    QVector<QJsonObject> rows;
    while (q.next()) {
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(q.value(0).toString().toUtf8(), &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject()) {
            return kvp::Result<QVector<QJsonObject>>::failure(
                kvp::ErrorCode::Parse, QStringLiteral("corrupt record in ") + collection);
        }
        rows.append(doc.object());
    }
    return kvp::Result<QVector<QJsonObject>>::success(rows);
}

bool SqliteRecordStore::begin()
{
    if (!ensureReady().ok())
        return false;
    if (m_txDepth == 0 && !m_conn.beginImmediate())
        return false;
    ++m_txDepth;
    return true;
}

bool SqliteRecordStore::commit()
{
    if (m_txDepth <= 0)
        return false;
    --m_txDepth;
    if (m_txDepth > 0)
        return true;
    if (m_conn.commit())
        return true;
    // The top-level COMMIT did not end the transaction: SQLite keeps it open on
    // a busy, locked or I/O failure. Discard it here, because rollback() cannot:
    // it refuses to act once the depth is zero. Leaving it open would make every
    // later BEGIN IMMEDIATE fail with "cannot start a transaction within a
    // transaction".
    m_conn.rollback();
    return false;
}

void SqliteRecordStore::rollback()
{
    if (m_txDepth <= 0)
        return;
    m_txDepth = 0;
    m_conn.rollback();
}
