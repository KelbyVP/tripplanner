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
// Which TripPlanner collections sync, and their natural keys, is deliberately
// NOT declared here. That set is DISCOVERED on the server - migration
// 020_phase1_schema.js calls it "every define() collection with a scope
// relation" - and hand-listing it on the client would make a second author of
// it. Step 3.6 adopts sync with that set as a twinned pack; this step lands the
// library.

#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QJsonObject>
#include <QMap>
#include <QTemporaryDir>

#include <kvp/store/recordstore.h>
#include <kvp/sync/queue.h>
#include <kvp/sync/registry.h>

#include "store/CaptureSchema.h"

using namespace kvp::sync;

namespace {

/// TripPlanner's schema provider once the queue's own collections join it: the
/// two Brief 15 ledger collections plus the three the queue declares.
class ComposedSchemas : public kvp::store::SchemaProvider
{
public:
    ComposedSchemas()
    {
        for (const QString &name : m_capture.collections()) {
            const std::optional<kvp::store::CollectionSchema> schema = m_capture.schemaFor(name);
            if (schema.has_value())
                m_schemas.insert(name, *schema);
        }
        for (const kvp::store::CollectionSchema &schema : OfflineQueue::schemas())
            m_schemas.insert(schema.name, schema);
    }

    QStringList collections() const override { return m_schemas.keys(); }

    std::optional<kvp::store::CollectionSchema> schemaFor(const QString &name) const override
    {
        if (!m_schemas.contains(name))
            return std::nullopt;
        return m_schemas.value(name);
    }

    int captureCount() const { return int(m_capture.collections().size()); }
    int queueCount() const { return int(OfflineQueue::schemas().size()); }

private:
    CaptureSchema::Provider m_capture;
    QMap<QString, kvp::store::CollectionSchema> m_schemas;
};

CollectionRegistry oneCollection()
{
    CollectionRegistry registry;
    SyncedCollection days;
    days.name = QStringLiteral("days");
    days.naturalKey = {QStringLiteral("trip"), QStringLiteral("date")};
    days.tombstones = true;
    // product-spec 13.2 forbids last-write-wins here, so TripPlanner takes the
    // policy that never picks a winner.
    days.policy = ConflictPolicyKind::PreserveEveryVersion;
    registry.declare(days);
    return registry;
}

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
    void anEnvelopeSurvivesTheDiskAndTheProcess();
    void tripPlannerTakesThePolicyThatNeverPicksAWinner();
    void anUndeclaredCollectionCannotLeaveTheDevice();

private:
    QTemporaryDir m_dir;
    ComposedSchemas m_schemas;
};

void TstSyncQueueWiring::init()
{
    QDir(m_dir.path()).removeRecursively();
    QVERIFY(QDir().mkpath(m_dir.path()));
}

void TstSyncQueueWiring::theQueueCollectionsComposeWithTripPlannersOwn()
{
    QCOMPARE(m_schemas.collections().size(),
             m_schemas.captureCount() + m_schemas.queueCount());
    for (const QString &name : m_schemas.collections()) {
        const std::optional<kvp::store::CollectionSchema> schema = m_schemas.schemaFor(name);
        QVERIFY2(schema.has_value(), qPrintable(name));
        QCOMPARE(kvp::store::validateSchema(*schema), QStringList());
    }
}

void TstSyncQueueWiring::noQueueCollectionCollidesWithACaptureCollection()
{
    // A collision would silently merge the queue's rows into a ledger, which is
    // the kind of thing a composed provider hides until the first crossing.
    CaptureSchema::Provider capture;
    for (const kvp::store::CollectionSchema &schema : OfflineQueue::schemas())
        QVERIFY2(!capture.schemaFor(schema.name).has_value(), qPrintable(schema.name));
}

void TstSyncQueueWiring::anEnvelopeSurvivesTheDiskAndTheProcess()
{
    const CollectionRegistry registry = oneCollection();
    {
        kvp::store::FileRecordStore store(m_dir.path(), m_schemas);
        OfflineQueue queue(store, registry);
        QVERIFY(queue.enqueue(QStringLiteral("days"), oneEdit()).ok());
    }
    kvp::store::FileRecordStore store(m_dir.path(), m_schemas);
    OfflineQueue queue(store, registry);
    const auto pending = queue.pending(QStringLiteral("days"));
    QVERIFY(pending.ok());
    QCOMPARE(pending.value().size(), 1);
    QCOMPARE(pending.value().at(0).changed.value(QStringLiteral("all_aboard")).base.toString(),
             QStringLiteral("16:30"));
}

void TstSyncQueueWiring::tripPlannerTakesThePolicyThatNeverPicksAWinner()
{
    const CollectionRegistry registry = oneCollection();
    QCOMPARE(registry.lookup(QStringLiteral("days"))->policy,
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
    kvp::store::FileRecordStore store(m_dir.path(), m_schemas);
    const CollectionRegistry registry = oneCollection();
    OfflineQueue queue(store, registry);
    PushEnvelope envelope = oneEdit();
    QVERIFY(!queue.enqueue(QStringLiteral("memories"), envelope).ok());
}

QTEST_MAIN(TstSyncQueueWiring)
#include "tst_sync_queue_wiring.moc"
