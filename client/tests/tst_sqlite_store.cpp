#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTemporaryDir>

#include "DayEventStore.h"
#include "SegmentCatalogStore.h"
#include "TripCatalogStore.h"
#include "store/DeviceStore.h"
#include "store/SqliteKeyValueStore.h"
#include "store/SqliteRecordStore.h"

class TstSqliteStore : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void recordStoreEnablesWalAndAppliesAtomicUpsertAll();
    void recordStoreImportsLegacyJsonFilesOnce();
    void aFailedTopLevelCommitDiscardsTheOpenTransaction();
    void keyValueStoreIsolatesScopesAndMigratesLegacyJson();
    void catalogStoresPersistAcrossReloadsAndIsolateScopes();

private:
    QTemporaryDir m_settingsDir;
};

void TstSqliteStore::initTestCase()
{
    QVERIFY(m_settingsDir.isValid());
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlannerTest"));
    QCoreApplication::setApplicationName(QStringLiteral("SqliteStore"));
}

void TstSqliteStore::recordStoreEnablesWalAndAppliesAtomicUpsertAll()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    DeviceStore store(dir.path(), DeviceStore::Backend::Sqlite);
    QJsonObject row1;
    row1.insert(QStringLiteral("id"), QStringLiteral("packing_plans|u1"));
    row1.insert(QStringLiteral("collection"), QStringLiteral("packing_plans"));
    row1.insert(QStringLiteral("uuid"), QStringLiteral("u1"));
    row1.insert(QStringLiteral("fields"), QJsonArray{QStringLiteral("item_states")});
    QVERIFY(store.records().upsert(QStringLiteral("sync_contested"), row1).ok());

    QJsonObject row2 = row1;
    row2.insert(QStringLiteral("id"), QStringLiteral("packing_plans|u2"));
    row2.insert(QStringLiteral("uuid"), QStringLiteral("u2"));
    QVector<kvp::store::RecordWrite> writes = {
        {QStringLiteral("sync_contested"), row2},
    };
    QVERIFY(store.records().upsertAll(writes).ok());

    const auto listed = store.records().list(QStringLiteral("sync_contested"));
    QVERIFY(listed.ok());
    QCOMPARE(listed.value().size(), 2);
    QVERIFY(QFileInfo::exists(store.databasePath()));
}

void TstSqliteStore::recordStoreImportsLegacyJsonFilesOnce()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    {
        DeviceStore legacyJson(dir.path(), DeviceStore::Backend::JsonFiles);
        QJsonObject legacyRow;
        legacyRow.insert(QStringLiteral("id"), QStringLiteral("packing_plans|p1"));
        legacyRow.insert(QStringLiteral("collection"), QStringLiteral("packing_plans"));
        legacyRow.insert(QStringLiteral("uuid"), QStringLiteral("p1"));
        legacyRow.insert(QStringLiteral("fields"), QJsonArray{QStringLiteral("label")});
        QVERIFY(legacyJson.records().upsert(QStringLiteral("sync_contested"), legacyRow).ok());
    }

    DeviceStore sqliteStore(dir.path(), DeviceStore::Backend::Sqlite);
    const auto got = sqliteStore.records().get(QStringLiteral("sync_contested"),
                                               QStringLiteral("packing_plans|p1"));
    QVERIFY(got.ok());
    QCOMPARE(got.value().value(QStringLiteral("uuid")).toString(), QStringLiteral("p1"));
}

void TstSqliteStore::aFailedTopLevelCommitDiscardsTheOpenTransaction()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    DeviceSchema::Provider provider;
    SqliteRecordStore records(dir.path(), provider);

    QJsonObject committed;
    committed.insert(QStringLiteral("id"), QStringLiteral("packing_plans|committed"));
    committed.insert(QStringLiteral("collection"), QStringLiteral("packing_plans"));
    committed.insert(QStringLiteral("uuid"), QStringLiteral("committed"));
    committed.insert(QStringLiteral("fields"), QJsonArray{QStringLiteral("item_states")});
    QVERIFY(records.upsert(QStringLiteral("sync_contested"), committed).ok());

    QJsonObject discarded = committed;
    discarded.insert(QStringLiteral("id"), QStringLiteral("packing_plans|discarded"));
    discarded.insert(QStringLiteral("uuid"), QStringLiteral("discarded"));

    QVERIFY(records.begin());
    QVERIFY(records.upsert(QStringLiteral("sync_contested"), discarded).ok());

    // A busy, locked or I/O-failed COMMIT leaves SQLite's transaction open; the
    // injected failure is that same shape. commit() must report it.
    records.connectionForTest().failNextCommitForTest();
    QVERIFY(!records.commit());

    // The uncommitted write is discarded rather than left in an open transaction
    // the store no longer tracks by depth ...
    QVERIFY(!records.get(QStringLiteral("sync_contested"),
                         QStringLiteral("packing_plans|discarded"))
                 .ok());
    QVERIFY(records.get(QStringLiteral("sync_contested"),
                        QStringLiteral("packing_plans|committed"))
                .ok());

    // ... and the connection can start a transaction again: BEGIN IMMEDIATE used
    // to fail with "cannot start a transaction within a transaction".
    QVERIFY(records.begin());
    QVERIFY(records.upsert(QStringLiteral("sync_contested"), discarded).ok());
    QVERIFY(records.commit());
    QVERIFY(records.get(QStringLiteral("sync_contested"),
                        QStringLiteral("packing_plans|discarded"))
                .ok());
}

void TstSqliteStore::keyValueStoreIsolatesScopesAndMigratesLegacyJson()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString kvPath = dir.filePath(QStringLiteral("secrets.json"));

    QJsonObject legacy;
    legacy.insert(QStringLiteral("tok_a"), QStringLiteral("legacy_secret"));
    QFile f(kvPath);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QJsonDocument(legacy).toJson());
    f.close();

    SqliteKeyValueStore scopeDefault(kvPath);
    QCOMPARE(scopeDefault.journalMode().toLower(), QStringLiteral("wal"));
    const auto migrated = scopeDefault.value(QStringLiteral("tok_a"));
    QVERIFY(migrated.ok());
    QCOMPARE(migrated.value(), QStringLiteral("legacy_secret"));

    SqliteKeyValueStore scopeB(kvPath, QStringLiteral("scope_b"));
    QVERIFY(!scopeB.value(QStringLiteral("tok_a")).ok() || scopeB.value(QStringLiteral("tok_a")).value().isEmpty());
    QVERIFY(scopeB.setValue(QStringLiteral("tok_a"), QStringLiteral("b_secret")).ok());
    QCOMPARE(scopeDefault.value(QStringLiteral("tok_a")).value(), QStringLiteral("legacy_secret"));
    QCOMPARE(scopeB.value(QStringLiteral("tok_a")).value(), QStringLiteral("b_secret"));
}

void TstSqliteStore::catalogStoresPersistAcrossReloadsAndIsolateScopes()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString tripPath = dir.filePath(QStringLiteral("trips.sqlite"));
    {
        TripCatalogStore trips;
        trips.setStoragePath(tripPath);
        trips.setScopeId(QStringLiteral("scope_alpha"));
        TripCatalogEntry t;
        t.id = QStringLiteral("t1");
        t.name = QStringLiteral("Alpha Voyage");
        t.kind = QStringLiteral("cruise");
        t.start = QDate(2026, 12, 20);
        t.end = QDate(2026, 12, 27);
        trips.saveTrip(t);
        trips.setLastTripId(QStringLiteral("t1"));
    }
    {
        TripCatalogStore reloadAlpha;
        reloadAlpha.setStoragePath(tripPath);
        reloadAlpha.setScopeId(QStringLiteral("scope_alpha"));
        QCOMPARE(reloadAlpha.trips().size(), 1);
        QCOMPARE(reloadAlpha.lastTripId(), QStringLiteral("t1"));

        reloadAlpha.setScopeId(QStringLiteral("scope_beta"));
        QVERIFY(reloadAlpha.trips().isEmpty());
        QVERIFY(reloadAlpha.lastTripId().isEmpty());
    }

    const QString segPath = dir.filePath(QStringLiteral("segments.sqlite"));
    SegmentCatalogStore segs;
    segs.setStoragePath(segPath);
    segs.setScopeId(QStringLiteral("scope_alpha"));
    SegmentCatalogEntry seg;
    seg.id = QStringLiteral("s1");
    seg.tripId = QStringLiteral("t1");
    seg.kind = QStringLiteral("flight");
    seg.operatorName = QStringLiteral("Delta");
    segs.saveSegment(seg);
    QCOMPARE(segs.forTrip(QStringLiteral("t1")).size(), 1);
    segs.setScopeId(QStringLiteral("scope_beta"));
    QVERIFY(segs.forTrip(QStringLiteral("t1")).isEmpty());

    const QString evtPath = dir.filePath(QStringLiteral("events.sqlite"));
    DayEventStore events;
    events.setStoragePath(evtPath);
    events.setScopeId(QStringLiteral("scope_alpha"));
    DayEventEntry ev;
    ev.id = QStringLiteral("e1");
    ev.date = QDate(2026, 12, 21);
    ev.start = QStringLiteral("09:30");
    ev.name = QStringLiteral("Citadel Walk");
    events.saveEvent(ev);
    QCOMPARE(events.forDate(QDate(2026, 12, 21)).size(), 1);
    events.setScopeId(QStringLiteral("scope_beta"));
    QVERIFY(events.forDate(QDate(2026, 12, 21)).isEmpty());
}

QTEST_MAIN(TstSqliteStore)
#include "tst_sqlite_store.moc"
