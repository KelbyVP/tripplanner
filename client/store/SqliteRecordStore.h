#pragma once

#include "store/SqliteConnection.h"

#include <kvp/core/result.h>
#include <kvp/store/recordstore.h>
#include <kvp/store/schema.h>
#include <kvp/store/writebatch.h>

#include <QJsonObject>
#include <QString>
#include <QVector>

namespace kvp {
namespace store {

/// Mixed put/remove batch executed atomically inside BEGIN IMMEDIATE ... COMMIT.
class WriteBatch
{
public:
    struct Operation
    {
        enum class Kind { Put, Remove };

        Kind kind = Kind::Put;
        QString collection;
        QString key;
        QJsonObject record;
    };

    void put(const QString &collection, const QJsonObject &record)
    {
        m_ops.append(Operation{Operation::Kind::Put, collection, QString(), record});
    }

    void upsert(const QString &collection, const QJsonObject &record) { put(collection, record); }

    void remove(const QString &collection, const QString &key)
    {
        m_ops.append(Operation{Operation::Kind::Remove, collection, key, QJsonObject()});
    }

    void clear() { m_ops.clear(); }
    bool isEmpty() const { return m_ops.isEmpty(); }
    int size() const { return m_ops.size(); }
    const QVector<Operation> &operations() const { return m_ops; }

private:
    QVector<Operation> m_ops;
};

} // namespace store
} // namespace kvp

/// WAL-mode SQLite implementation of kvp::store::IRecordStore and IWriteBatch.
class SqliteRecordStore final : public kvp::store::IRecordStore,
                                public kvp::store::IWriteBatch
{
public:
    using WriteBatch = kvp::store::WriteBatch;

    SqliteRecordStore(QString root, const kvp::store::SchemaProvider &schema);
    ~SqliteRecordStore() override = default;

    SqliteRecordStore(const SqliteRecordStore &) = delete;
    SqliteRecordStore &operator=(const SqliteRecordStore &) = delete;

    QString databasePath() const;
    QString pathFor(const QString &collection) const;
    QString legacyPathFor(const QString &collection) const;

    QString journalMode() const;
    int busyTimeout() const;
    bool foreignKeysEnabled() const;

    kvp::Result<void> put(const QString &collection, const QJsonObject &record);
    kvp::Result<void> upsert(const QString &collection, const QJsonObject &record) override;
    kvp::Result<void> upsertAll(const QVector<kvp::store::RecordWrite> &writes) override;
    kvp::Result<void> apply(const kvp::store::WriteBatch &batch);
    kvp::Result<QJsonObject> get(const QString &collection, const QString &key) const override;
    kvp::Result<QVector<QJsonObject>> list(const QString &collection) const override;
    kvp::Result<void> remove(const QString &collection, const QString &key) override;

    bool begin() override;
    bool commit() override;
    void rollback() override;

    /// Test seam: the connection this store owns, so a test can inject a COMMIT
    /// failure. Production code never asks for it.
    SqliteConnection &connectionForTest() { return m_conn; }

private:
    kvp::Result<kvp::store::CollectionSchema> schemaFor(const QString &collection) const;
    kvp::Result<void> ensureReady() const;
    kvp::Result<QVector<QJsonObject>> parseLegacyFile(
        const kvp::store::CollectionSchema &schema,
        const QString &legacyPath,
        const QByteArray &bytes) const;
    kvp::Result<void> upsertRow(const QString &collection,
                                const QString &key,
                                const QJsonObject &record) const;
    kvp::Result<void> removeRow(const QString &collection, const QString &key) const;
    kvp::Result<void> markMigrated(const QString &collection) const;

    QString m_root;
    const kvp::store::SchemaProvider &m_schema;
    mutable SqliteConnection m_conn;
    mutable bool m_initialized = false;
    int m_txDepth = 0;
    int m_savepointSeq = 0;
};
