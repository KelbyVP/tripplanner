#pragma once

#include <kvp/core/result.h>

#include <QSqlDatabase>
#include <QString>
#include <Qt>

/// Per-instance WAL-mode SQLite connection owner with safe removeDatabase teardown.
class SqliteConnection
{
public:
    struct PathResolution
    {
        QString dbPath;
        QString legacyJsonPath;
        bool blockedByDirectory = false;
    };

    SqliteConnection() = default;
    explicit SqliteConnection(const QString &dbPath);
    ~SqliteConnection();

    SqliteConnection(const SqliteConnection &) = delete;
    SqliteConnection &operator=(const SqliteConnection &) = delete;

    void setDatabasePath(const QString &dbPath);
    const QString &databasePath() const { return m_dbPath; }
    bool isOpen() const;

    kvp::Result<void> ensureOpen();
    void close();

    QSqlDatabase database() const;
    QString journalMode();
    int busyTimeout();
    bool foreignKeysEnabled();

    bool execSql(const QString &sql, QString *errorOut = nullptr);
    bool beginImmediate(QString *errorOut = nullptr);
    bool commit(QString *errorOut = nullptr);
    void rollback();

    /// Test seam: the next commit() reports failure without running COMMIT, so the
    /// open transaction stays in place exactly as a busy or failed COMMIT leaves it.
    /// One-shot. Production code never calls this.
    void failNextCommitForTest() { m_failNextCommit = true; }

    static PathResolution resolveStoragePath(const QString &requestedPath);
    static bool hasSqliteHeader(const QString &filePath);

private:
    QString m_dbPath;
    QString m_connectionName;
    Qt::HANDLE m_ownerThread = nullptr;
    bool m_failNextCommit = false;
};
