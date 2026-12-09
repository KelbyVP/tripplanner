#include "store/SqliteConnection.h"

#include <QAtomicInteger>
#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QMutex>
#include <QMutexLocker>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QThread>
#include <QVariant>

namespace {

QAtomicInteger<quint64> g_nextConnId{1};
const QByteArray kSqliteMagic = QByteArrayLiteral("SQLite format 3\0");

QMutex &registryMutex()
{
    static QMutex *const mtx = new QMutex();
    return *mtx;
}

QSet<SqliteConnection *> &liveConnections()
{
    static QSet<SqliteConnection *> *const set = new QSet<SqliteConnection *>();
    return *set;
}

bool g_postRoutineRegistered = false;
bool g_appShutDown = false;

void closeRemainingConnectionsOnAppExit()
{
    QList<SqliteConnection *> snapshot;
    {
        QMutexLocker lock(&registryMutex());
        snapshot = liveConnections().values();
    }
    for (SqliteConnection *conn : snapshot) {
        if (conn)
            conn->close();
    }
    QMutexLocker lock(&registryMutex());
    g_appShutDown = true;
}

void registerConnection(SqliteConnection *conn)
{
    QMutexLocker lock(&registryMutex());
    liveConnections().insert(conn);
    if (!g_postRoutineRegistered && QCoreApplication::instance()) {
        g_postRoutineRegistered = true;
        qAddPostRoutine(&closeRemainingConnectionsOnAppExit);
    }
}

void unregisterConnection(SqliteConnection *conn)
{
    QMutexLocker lock(&registryMutex());
    liveConnections().remove(conn);
}

QString normPath(const QString &p)
{
    return p.isEmpty() ? QString() : QDir::cleanPath(QFileInfo(p).absoluteFilePath());
}

QString nextConnName()
{
    const quint64 seq = g_nextConnId.fetchAndAddRelaxed(1);
    const quintptr tid = reinterpret_cast<quintptr>(QThread::currentThreadId());
    return QStringLiteral("tp_sql_%1_%2").arg(tid, 0, 16).arg(seq);
}

} // namespace

SqliteConnection::SqliteConnection(const QString &dbPath)
    : m_dbPath(normPath(dbPath))
{
}

SqliteConnection::~SqliteConnection()
{
    close();
    unregisterConnection(this);
}

void SqliteConnection::setDatabasePath(const QString &dbPath)
{
    const QString cleaned = normPath(dbPath);
    if (m_dbPath == cleaned)
        return;
    close();
    m_dbPath = cleaned;
}

bool SqliteConnection::isOpen() const
{
    if (m_connectionName.isEmpty() || m_ownerThread != QThread::currentThreadId())
        return false;
    const QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
    return db.isValid() && db.isOpen();
}

bool SqliteConnection::hasSqliteHeader(const QString &filePath)
{
    QFile f(filePath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly))
        return false;
    if (f.size() == 0)
        return true;
    const QByteArray head = f.read(16);
    return head.size() == 16 && head == kSqliteMagic;
}

SqliteConnection::PathResolution SqliteConnection::resolveStoragePath(const QString &requestedPath)
{
    PathResolution out;
    if (requestedPath.isEmpty())
        return out;

    const QString abs = normPath(requestedPath);
    const QFileInfo info(abs);
    if (info.exists() && info.isDir()) {
        out.dbPath = abs;
        out.blockedByDirectory = true;
        return out;
    }

    if (abs.endsWith(QStringLiteral(".json"), Qt::CaseInsensitive)) {
        out.legacyJsonPath = abs;
        out.dbPath = abs.left(abs.size() - 5) + QStringLiteral(".sqlite");
        return out;
    }

    out.dbPath = abs;
    if (abs.endsWith(QStringLiteral(".sqlite"), Qt::CaseInsensitive))
        out.legacyJsonPath = abs.left(abs.size() - 7) + QStringLiteral(".json");
    else if (abs.endsWith(QStringLiteral(".db"), Qt::CaseInsensitive))
        out.legacyJsonPath = abs.left(abs.size() - 3) + QStringLiteral(".json");

    if (info.exists() && info.isFile() && info.size() > 0 && !hasSqliteHeader(abs)) {
        QFile raw(abs);
        if (raw.open(QIODevice::ReadOnly)) {
            QJsonParseError err{};
            const QJsonDocument doc = QJsonDocument::fromJson(raw.readAll(), &err);
            raw.close();
            if (err.error == QJsonParseError::NoError && doc.isObject()) {
                const QString backup = abs + QStringLiteral(".legacy.json");
                QFile::remove(backup);
                if (QFile::rename(abs, backup))
                    out.legacyJsonPath = backup;
            }
        }
    }
    return out;
}

kvp::Result<void> SqliteConnection::ensureOpen()
{
    if (m_dbPath.isEmpty())
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, QStringLiteral("empty db path"));
    if (isOpen())
        return kvp::Result<void>::success();
    if (!m_connectionName.isEmpty())
        close();

    const QFileInfo dbInfo(m_dbPath);
    if (dbInfo.exists() && dbInfo.isDir())
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, m_dbPath);

    const QString parentPath = dbInfo.absolutePath();
    if ((QFileInfo::exists(parentPath) && !QFileInfo(parentPath).isDir())
        || !QDir().mkpath(parentPath)) {
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, m_dbPath);
    }
    if (dbInfo.exists() && dbInfo.isFile() && dbInfo.size() > 0 && !hasSqliteHeader(m_dbPath))
        return kvp::Result<void>::failure(kvp::ErrorCode::Parse, m_dbPath);

    const QString connName = nextConnName();
    bool ok = false;
    QString err;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName);
        db.setDatabaseName(m_dbPath);
        ok = db.open();
        if (!ok)
            err = db.lastError().text();
    }
    if (!ok) {
        QSqlDatabase::removeDatabase(connName);
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, err);
    }

    m_connectionName = connName;
    m_ownerThread = QThread::currentThreadId();
    registerConnection(this);
    if (!execSql(QStringLiteral("PRAGMA busy_timeout=5000;"), &err)
        || !execSql(QStringLiteral("PRAGMA journal_mode=WAL;"), &err)
        || !execSql(QStringLiteral("PRAGMA synchronous=NORMAL;"), &err)
        || !execSql(QStringLiteral("PRAGMA foreign_keys=ON;"), &err)) {
        close();
        return kvp::Result<void>::failure(kvp::ErrorCode::Database, err);
    }
    return kvp::Result<void>::success();
}

void SqliteConnection::close()
{
    if (m_connectionName.isEmpty())
        return;
    const QString name = m_connectionName;
    m_connectionName.clear();
    m_ownerThread = nullptr;
    {
        QMutexLocker lock(&registryMutex());
        liveConnections().remove(this);
        if (g_appShutDown)
            return;
    }
    {
        QSqlDatabase db = QSqlDatabase::database(name, false);
        if (db.isValid() && db.isOpen())
            db.close();
    }
    QSqlDatabase::removeDatabase(name);
}

QSqlDatabase SqliteConnection::database() const
{
    return m_connectionName.isEmpty() ? QSqlDatabase()
                                      : QSqlDatabase::database(m_connectionName, false);
}

QString SqliteConnection::journalMode()
{
    if (!ensureOpen().ok())
        return QString();
    QSqlQuery q(database());
    return (q.exec(QStringLiteral("PRAGMA journal_mode;")) && q.next())
               ? q.value(0).toString().trimmed().toLower()
               : QString();
}

int SqliteConnection::busyTimeout()
{
    if (!ensureOpen().ok())
        return -1;
    QSqlQuery q(database());
    return (q.exec(QStringLiteral("PRAGMA busy_timeout;")) && q.next()) ? q.value(0).toInt() : -1;
}

bool SqliteConnection::foreignKeysEnabled()
{
    if (!ensureOpen().ok())
        return false;
    QSqlQuery q(database());
    return q.exec(QStringLiteral("PRAGMA foreign_keys;")) && q.next() && q.value(0).toInt() != 0;
}

bool SqliteConnection::execSql(const QString &sql, QString *errorOut)
{
    for (int attempt = 0; attempt < 8; ++attempt) {
        QSqlQuery q(database());
        if (q.exec(sql))
            return true;
        const QString err = q.lastError().text();
        if (errorOut)
            *errorOut = err;
        if (!err.contains(QStringLiteral("locked"), Qt::CaseInsensitive)
            && !err.contains(QStringLiteral("busy"), Qt::CaseInsensitive)) {
            return false;
        }
        QThread::msleep(10);
    }
    return false;
}

bool SqliteConnection::beginImmediate(QString *errorOut)
{
    return execSql(QStringLiteral("BEGIN IMMEDIATE;"), errorOut);
}

bool SqliteConnection::commit(QString *errorOut)
{
    if (m_failNextCommit) {
        m_failNextCommit = false;
        if (errorOut)
            *errorOut = QStringLiteral("injected COMMIT failure");
        return false;
    }
    return execSql(QStringLiteral("COMMIT;"), errorOut);
}

void SqliteConnection::rollback()
{
    if (!isOpen())
        return;
    QSqlQuery q(database());
    q.exec(QStringLiteral("ROLLBACK;"));
}
