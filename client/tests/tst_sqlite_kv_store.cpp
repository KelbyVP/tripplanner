#include <QtTest>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "store/SqliteKeyValueStore.h"

class TstSqliteKeyValueStore : public QObject
{
    Q_OBJECT

private slots:
    void emptyPathRefusesEveryCall();
    void setValueReadsBackAndOverwrites();
    void scopesAreIsolated();
    void removeAndClearScope();
    void emptyKeysAreRefused();
    void legacyJsonImportsOnce();
    void corruptLegacyJsonFailsClosed();
    void storagePathSwitchReopens();
};

void TstSqliteKeyValueStore::emptyPathRefusesEveryCall()
{
    SqliteKeyValueStore store(QString{});
    QVERIFY(!store.setValue(QStringLiteral("k"), QStringLiteral("v")).ok());
    QVERIFY(!store.value(QStringLiteral("k")).ok());
    QVERIFY(!store.remove(QStringLiteral("k")).ok());
    QVERIFY(!store.clearScope().ok());
    QVERIFY(store.journalMode().isEmpty());
}

void TstSqliteKeyValueStore::setValueReadsBackAndOverwrites()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SqliteKeyValueStore store(dir.filePath(QStringLiteral("kv.sqlite")));
    QCOMPARE(store.journalMode().toLower(), QStringLiteral("wal"));
    QVERIFY(store.setValue(QStringLiteral("currency"), QStringLiteral("EUR")).ok());
    auto got = store.value(QStringLiteral("currency"));
    QVERIFY(got.ok());
    QCOMPARE(got.value(), QStringLiteral("EUR"));
    QVERIFY(store.setValue(QStringLiteral("currency"), QStringLiteral("USD")).ok());
    QCOMPARE(store.value(QStringLiteral("currency")).value(), QStringLiteral("USD"));
    const auto missing = store.value(QStringLiteral("absent"));
    QVERIFY(!missing.ok());
    QCOMPARE(missing.error().code, kvp::ErrorCode::NotFound);
}

void TstSqliteKeyValueStore::scopesAreIsolated()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SqliteKeyValueStore store(dir.filePath(QStringLiteral("kv.sqlite")), QStringLiteral("  "));
    QCOMPARE(store.scopeId(), QStringLiteral("default"));
    QVERIFY(store.setValue(QStringLiteral("k"), QStringLiteral("default-value")).ok());
    store.setScopeId(QStringLiteral("user-a"));
    QCOMPARE(store.scopeId(), QStringLiteral("user-a"));
    QVERIFY(!store.value(QStringLiteral("k")).ok());
    QVERIFY(store.setValue(QStringLiteral("k"), QStringLiteral("a-value")).ok());
    QCOMPARE(store.value(QStringLiteral("k")).value(), QStringLiteral("a-value"));
    store.setScopeId(QString{});
    QCOMPARE(store.value(QStringLiteral("k")).value(), QStringLiteral("default-value"));
}

void TstSqliteKeyValueStore::removeAndClearScope()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SqliteKeyValueStore store(dir.filePath(QStringLiteral("kv.sqlite")), QStringLiteral("s1"));
    QVERIFY(store.setValue(QStringLiteral("a"), QStringLiteral("1")).ok());
    QVERIFY(store.setValue(QStringLiteral("b"), QStringLiteral("2")).ok());
    QVERIFY(store.remove(QStringLiteral("a")).ok());
    QVERIFY(!store.value(QStringLiteral("a")).ok());
    const auto again = store.remove(QStringLiteral("a"));
    QVERIFY(!again.ok());
    QCOMPARE(again.error().code, kvp::ErrorCode::NotFound);

    store.setScopeId(QStringLiteral("s2"));
    QVERIFY(store.setValue(QStringLiteral("b"), QStringLiteral("other")).ok());
    store.setScopeId(QStringLiteral("s1"));
    QVERIFY(store.clearScope().ok());
    QVERIFY(!store.value(QStringLiteral("b")).ok());
    store.setScopeId(QStringLiteral("s2"));
    QCOMPARE(store.value(QStringLiteral("b")).value(), QStringLiteral("other"));
}

void TstSqliteKeyValueStore::emptyKeysAreRefused()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SqliteKeyValueStore store(dir.filePath(QStringLiteral("kv.sqlite")));
    QVERIFY(!store.setValue(QString{}, QStringLiteral("v")).ok());
    QVERIFY(!store.value(QString{}).ok());
    QVERIFY(!store.remove(QString{}).ok());
}

void TstSqliteKeyValueStore::legacyJsonImportsOnce()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString legacy = dir.filePath(QStringLiteral("prefs.json"));
    {
        QFile f(legacy);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(R"({"theme":"night","count":3,"":"skip","lang":"en"})");
    }
    {
        SqliteKeyValueStore store(legacy);
        QVERIFY(store.databasePath().endsWith(QStringLiteral("prefs.sqlite")));
        QCOMPARE(store.storagePath(), legacy);
        QCOMPARE(store.value(QStringLiteral("theme")).value(), QStringLiteral("night"));
        QCOMPARE(store.value(QStringLiteral("lang")).value(), QStringLiteral("en"));
        // Non-string values are not imported.
        QVERIFY(!store.value(QStringLiteral("count")).ok());
        QVERIFY(store.setValue(QStringLiteral("theme"), QStringLiteral("day")).ok());
    }
    // A second open does not re-import over the newer value.
    SqliteKeyValueStore reopened(legacy);
    QCOMPARE(reopened.value(QStringLiteral("theme")).value(), QStringLiteral("day"));
}

void TstSqliteKeyValueStore::corruptLegacyJsonFailsClosed()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString legacy = dir.filePath(QStringLiteral("broken.json"));
    {
        QFile f(legacy);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{not json");
    }
    SqliteKeyValueStore store(legacy);
    const auto r = store.setValue(QStringLiteral("k"), QStringLiteral("v"));
    QVERIFY(!r.ok());
    QCOMPARE(r.error().code, kvp::ErrorCode::Parse);
}

void TstSqliteKeyValueStore::storagePathSwitchReopens()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SqliteKeyValueStore store(dir.filePath(QStringLiteral("one.sqlite")));
    QVERIFY(store.setValue(QStringLiteral("k"), QStringLiteral("one")).ok());
    store.setStoragePath(dir.filePath(QStringLiteral("two.sqlite")));
    QVERIFY(!store.value(QStringLiteral("k")).ok());
    QVERIFY(store.setValue(QStringLiteral("k"), QStringLiteral("two")).ok());
    store.setStoragePath(dir.filePath(QStringLiteral("one.sqlite")));
    QCOMPARE(store.value(QStringLiteral("k")).value(), QStringLiteral("one"));
    // A directory is not a store.
    store.setStoragePath(dir.path());
    QVERIFY(!store.setValue(QStringLiteral("k"), QStringLiteral("x")).ok());
}

QTEST_MAIN(TstSqliteKeyValueStore)
#include "tst_sqlite_kv_store.moc"
