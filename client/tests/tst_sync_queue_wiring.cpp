// TDD 01 Phase 5 step 5.3, TripPlanner's side: the shared queue is IN this
// build, over the store step 5.1 put here, and it speaks the envelope the
// server's own push route reads.
//
// The library's behaviour is covered by its own suite in kvp-shared, which is
// where its coverage belongs (verify-ui.ps1 excludes kit/vendor for exactly
// that reason). What this file proves is the wiring: the vendored copy links,
// the queue's bookkeeping collections compose with TripPlanner's own schema
// without a name colliding, and an envelope survives the disk. The key names
// themselves are held to the server by host/tests/tools/sync_envelope_twin.test.js,
// which derives the server's list rather than trusting either side.
//
// Which TripPlanner collections sync, and their natural keys, is not declared
// here either. That set is DISCOVERED on the server - migration
// 020_phase1_schema.js calls it "every define() collection with a scope
// relation" - and hand-listing it on the client would make a second author of
// it. Step 3.6 carries it across as a twinned pack, and this file now READS
// that pack: the registry below is built from
// kit/data/sync_collections/packs/, so the natural keys under test are the ones
// host/tests/schema/synced_collections_twin.test.js already held to the
// migrations. It used to declare `days` on (trip, date) by hand, which is a key
// no index and no tool on the server asserts - the second author, in miniature.

#include "TpNoModalDialogs.h"
#include "TpSyncPack.h"

#include <QtTest>
#include <QDir>
#include <QJsonObject>
#include <QMap>
#include <QTemporaryDir>

#include <kvp/store/recordstore.h>
#include <kvp/sync/queue.h>
#include <kvp/sync/registry.h>

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>

#include "store/CaptureSchema.h"
#include "store/DeviceSchema.h"
#include "store/DeviceStore.h"
#include "sync/SyncedCollections.h"

using namespace kvp::sync;

namespace {

PushEnvelope oneEdit()
{
    PushEnvelope envelope;
    envelope.uuid = QStringLiteral("day-03");
    envelope.userId = QStringLiteral("u1");
    envelope.updatedAt = QStringLiteral("2026-09-28 14:05:00.000Z");
    envelope.deviceId = QStringLiteral("dev-a");
    envelope.baseRev = 3;
    envelope.changed.insert(QStringLiteral("all_aboard"),
                            FieldChange{QJsonValue(QStringLiteral("16:30")),
                                        QJsonValue(QStringLiteral("17:00"))});
    return envelope;
}

} // namespace

class TstSyncQueueWiring : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void theQueueCollectionsComposeWithTripPlannersOwn();
    void noQueueCollectionCollidesWithACaptureCollection();
    void theRegistryIsTheShippedPack();
    void theBuiltAppCarriesThePackWithoutTheTree();
    void aPackRowThisBuildCannotResolveIsRefusedRatherThanDeclared();
    void anEnvelopeSurvivesTheDiskAndTheProcess();
    void tripPlannerTakesThePolicyThatNeverPicksAWinner();
    void anUndeclaredCollectionCannotLeaveTheDevice();

private:
    QTemporaryDir m_dir;
};

void TstSyncQueueWiring::init()
{
    QDir(m_dir.path()).removeRecursively();
    QVERIFY(QDir().mkpath(m_dir.path()));
}

void TstSyncQueueWiring::theQueueCollectionsComposeWithTripPlannersOwn()
{
    // The composition is the PRODUCTION provider now, not one this file builds:
    // step 3.6 folds the queue's three collections into DeviceSchema, so an
    // envelope lands in the same store as everything else this device keeps.
    DeviceSchema::Provider provider;
    const QStringList names = provider.collections();
    for (const kvp::store::CollectionSchema &schema : OfflineQueue::schemas()) {
        QVERIFY2(names.contains(schema.name), qPrintable(schema.name));
        const std::optional<kvp::store::CollectionSchema> mine =
            provider.schemaFor(schema.name);
        QVERIFY(mine.has_value());
        QCOMPARE(mine->keyField, schema.keyField);
        QCOMPARE(mine->fields.size(), schema.fields.size());
    }
    QCOMPARE(DeviceSchema::syncBookkeeping().size(), int(OfflineQueue::schemas().size()));
    for (const QString &name : names) {
        const std::optional<kvp::store::CollectionSchema> schema = provider.schemaFor(name);
        QVERIFY2(schema.has_value(), qPrintable(name));
        QCOMPARE(kvp::store::validateSchema(*schema), QStringList());
    }
    QCOMPARE(QSet<QString>(names.begin(), names.end()).size(), names.size());
}

void TstSyncQueueWiring::noQueueCollectionCollidesWithACaptureCollection()
{
    // A collision would silently merge the queue's rows into a ledger, which is
    // the kind of thing a composed provider hides until the first crossing.
    CaptureSchema::Provider capture;
    for (const kvp::store::CollectionSchema &schema : OfflineQueue::schemas())
        QVERIFY2(!capture.schemaFor(schema.name).has_value(), qPrintable(schema.name));
}

void TstSyncQueueWiring::theRegistryIsTheShippedPack()
{
    const QJsonObject pack = TpSyncPack::shippedSyncPack();
    QVERIFY(!pack.isEmpty());
    QStringList refusals;
    const CollectionRegistry registry = SyncedCollections::fromPack(pack, &refusals);
    // Every row the pack ships is one the library accepts. A refused row would
    // be a collection nobody could ever push, silently.
    QCOMPARE(refusals, QStringList());

    const QJsonArray syncs = pack.value(QStringLiteral("syncs")).toArray();
    QVERIFY(!syncs.isEmpty());
    QCOMPARE(registry.collections().size(), syncs.size());
    for (const QJsonValue &value : syncs) {
        const QJsonObject row = value.toObject();
        const QString name = row.value(QStringLiteral("name")).toString();
        const std::optional<SyncedCollection> declared = registry.lookup(name);
        QVERIFY2(declared.has_value(), qPrintable(name));
        QStringList key;
        for (const QJsonValue &field : row.value(QStringLiteral("natural_key")).toArray())
            key.append(field.toString());
        QCOMPARE(declared->naturalKey, key);
        QCOMPARE(declared->tombstones, row.value(QStringLiteral("tombstones")).toBool());
        // product-spec 13.2 forbids last-write-wins, and every TripPlanner row
        // takes the policy that never picks a winner.
        QCOMPARE(declared->policy, ConflictPolicyKind::PreserveEveryVersion);
    }

    // A collection the pack holds back does not sync, which is the fail-closed
    // half: nothing leaves the device because somebody forgot a branch.
    for (const QJsonValue &value : pack.value(QStringLiteral("not_yet")).toArray()) {
        const QString name = value.toObject().value(QStringLiteral("name")).toString();
        QVERIFY2(!registry.syncs(name), qPrintable(name));
    }
}

// I-2. Everything above reads the pack out of the source tree, which a shipped
// build does not have. A device that cannot read the pack syncs NOTHING - the
// registry is what says a collection may leave at all - so the app has to carry
// it, the way it carries the walk manifest and the fixture.
void TstSyncQueueWiring::theBuiltAppCarriesThePackWithoutTheTree()
{
    const CollectionRegistry shipped = SyncedCollections::shipped();
    QVERIFY(!shipped.collections().isEmpty());

    // The same registry the tree's pack builds, row for row: one pack, and the
    // resource is a copy of it rather than a second edition.
    const CollectionRegistry fromTree =
        SyncedCollections::fromPack(TpSyncPack::shippedSyncPack());
    QCOMPARE(shipped.collections(), fromTree.collections());
    for (const QString &name : fromTree.collections()) {
        const std::optional<SyncedCollection> mine = shipped.lookup(name);
        QVERIFY2(mine.has_value(), qPrintable(name));
        QCOMPARE(mine->naturalKey, fromTree.lookup(name)->naturalKey);
        QCOMPARE(mine->tombstones, fromTree.lookup(name)->tombstones);
        QCOMPARE(mine->policy, fromTree.lookup(name)->policy);
    }

    // The one collection a screen writes today. Named here rather than left to
    // the generic loop, because Pack is read-only on a device whose registry
    // does not carry it and the screen would say nothing about why.
    QVERIFY(shipped.syncs(QStringLiteral("packing_plans")));
    QVERIFY(!shipped.syncs(QStringLiteral("items")));
}

void TstSyncQueueWiring::aPackRowThisBuildCannotResolveIsRefusedRatherThanDeclared()
{
    QStringList refusals;
    QVERIFY(SyncedCollections::fromPack(QJsonObject(), &refusals).collections().isEmpty());
    QCOMPARE(refusals.size(), 1);

    // Reasons, not silence: each of these rows is wrong in one way, and a row
    // that was quietly dropped would look exactly like one that never synced.
    QJsonObject nameless;
    nameless.insert(QStringLiteral("policy"), QStringLiteral("preserve-every-version"));
    QJsonObject noKey;
    noKey.insert(QStringLiteral("name"), QStringLiteral("packing_plans"));
    noKey.insert(QStringLiteral("natural_key"), QStringLiteral("trip"));
    noKey.insert(QStringLiteral("policy"), QStringLiteral("preserve-every-version"));
    QJsonObject strangePolicy;
    strangePolicy.insert(QStringLiteral("name"), QStringLiteral("push_tokens"));
    strangePolicy.insert(QStringLiteral("natural_key"),
                         QJsonArray{QStringLiteral("token")});
    strangePolicy.insert(QStringLiteral("policy"), QStringLiteral("last-write-wins"));
    QJsonObject pack;
    pack.insert(QStringLiteral("syncs"),
                QJsonArray{nameless, noKey, strangePolicy});

    refusals.clear();
    const CollectionRegistry registry = SyncedCollections::fromPack(pack, &refusals);
    QVERIFY(registry.collections().isEmpty());
    QCOMPARE(refusals.size(), 4); // no name, not a list, no natural key, no policy
    QVERIFY(!registry.syncs(QStringLiteral("packing_plans")));
    QVERIFY(!registry.syncs(QStringLiteral("push_tokens")));

    // The refusal list is optional, and leaving it out refuses just the same.
    QVERIFY(SyncedCollections::fromPack(pack).collections().isEmpty());

    // Both policy words the library names resolve, and nothing else does.
    ConflictPolicyKind kind = ConflictPolicyKind::PreserveEveryVersion;
    QVERIFY(SyncedCollections::policyFromName(QStringLiteral("remote-envelope-wins"), &kind));
    QCOMPARE(kind, ConflictPolicyKind::RemoteEnvelopeWins);
    QVERIFY(SyncedCollections::policyFromName(QStringLiteral("preserve-every-version"), &kind));
    QCOMPARE(kind, ConflictPolicyKind::PreserveEveryVersion);
    QVERIFY(!SyncedCollections::policyFromName(QStringLiteral("newest-wins"), &kind));
    QVERIFY(!SyncedCollections::policyFromName(QStringLiteral("preserve-every-version"),
                                               nullptr));
}

void TstSyncQueueWiring::anEnvelopeSurvivesTheDiskAndTheProcess()
{
    const QJsonObject pack = TpSyncPack::shippedSyncPack();
    const CollectionRegistry registry = SyncedCollections::fromPack(pack);
    const QString collection = TpSyncPack::firstSyncedCollection(pack);
    QVERIFY(!collection.isEmpty());
    {
        DeviceStore store(m_dir.path());
        OfflineQueue queue(store.records(), registry);
        QVERIFY(queue.enqueue(collection, oneEdit()).ok());
    }
    DeviceStore store(m_dir.path());
    OfflineQueue queue(store.records(), registry);
    const auto pending = queue.pending(collection);
    QVERIFY(pending.ok());
    QCOMPARE(pending.value().size(), 1);
    QCOMPARE(pending.value().at(0).changed.value(QStringLiteral("all_aboard")).base.toString(),
             QStringLiteral("16:30"));
}

void TstSyncQueueWiring::tripPlannerTakesThePolicyThatNeverPicksAWinner()
{
    const QJsonObject pack = TpSyncPack::shippedSyncPack();
    const CollectionRegistry registry = SyncedCollections::fromPack(pack);
    QCOMPARE(registry.lookup(TpSyncPack::firstSyncedCollection(pack))->policy,
             ConflictPolicyKind::PreserveEveryVersion);
    const EnvelopeStamp remote{QDateTime::fromSecsSinceEpoch(2000, Qt::UTC),
                               QStringLiteral("dev-b")};
    const EnvelopeStamp local{QDateTime::fromSecsSinceEpoch(1000, Qt::UTC),
                              QStringLiteral("dev-a")};
    QCOMPARE(policyFor(ConflictPolicyKind::PreserveEveryVersion).decide(remote, local),
             ConflictOutcome::Preserve);
}

void TstSyncQueueWiring::anUndeclaredCollectionCannotLeaveTheDevice()
{
    DeviceStore store(m_dir.path());
    const CollectionRegistry registry = SyncedCollections::fromPack(TpSyncPack::shippedSyncPack());
    OfflineQueue queue(store.records(), registry);
    PushEnvelope envelope = oneEdit();
    // `memories` is held back by name in the pack, with its reason.
    QVERIFY(!queue.enqueue(QStringLiteral("memories"), envelope).ok());
    // And so is a collection that does not sync at all.
    QVERIFY(!queue.enqueue(QStringLiteral("nothing_like_this"), envelope).ok());
}

QTEST_MAIN(TstSyncQueueWiring)
#include "tst_sync_queue_wiring.moc"
