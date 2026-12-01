// TDD 01 Phase 3 step 3.6, the writer's side.
//
// `ITripRepository::enqueue` and `::pending` have been on the interface since
// Brief 10 and were answered by two stubs returning nothing. These cases cover
// what answers them now: `WriteProject`, the one place a wire row's `rev`
// becomes a `base_rev`, and `WriteQueue`, the durable queue behind them.
//
// The registry under test is the shipped pack, never a copy written here: the
// natural keys in kit/data/sync_collections/packs/ were already held to the
// migrations by host/tests/schema/synced_collections_twin.test.js, and a row
// hand-written in this file would be the second author that pack exists to
// stop.

#include "TpNoModalDialogs.h"
#include "TpSyncPack.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <cmath>
#include <limits>

#include <kvp/store/recordstore.h>
#include <kvp/sync/queue.h>
#include <kvp/sync/registry.h>

#include "store/DeviceSchema.h"
#include "store/DeviceStore.h"
#include "sync/SyncedCollections.h"
#include "sync/WriteProject.h"
#include "sync/WriteQueue.h"

using kvp::sync::CollectionRegistry;
using kvp::sync::PushResult;

namespace {

/// A store that reads and refuses to write.
///
/// No directory shape produces this - `FileRecordStore` reads and writes the
/// same file, so a root it cannot write is a root it cannot read either - and
/// it is what a full disk leaves behind. The queue must not answer with a
/// writeId for a write that reached no disk.
class ReadableUnwritableStore final : public kvp::store::IRecordStore
{
public:
    kvp::Result<void> upsert(const QString &, const QJsonObject &) override
    {
        return kvp::Result<void>::failure(kvp::ErrorCode::Database,
                                          QStringLiteral("no space left"));
    }
    kvp::Result<void> upsertAll(const QVector<kvp::store::RecordWrite> &) override
    {
        return kvp::Result<void>::failure(kvp::ErrorCode::Database,
                                          QStringLiteral("no space left"));
    }
    kvp::Result<QJsonObject> get(const QString &, const QString &) const override
    {
        return kvp::Result<QJsonObject>::failure(kvp::ErrorCode::NotFound, QStringLiteral("none"));
    }
    kvp::Result<QVector<QJsonObject>> list(const QString &) const override
    {
        return kvp::Result<QVector<QJsonObject>>::success({});
    }
    kvp::Result<void> remove(const QString &, const QString &) override
    {
        return kvp::Result<void>::success();
    }
};

/// A store that reads for a while and then stops.
///
/// It exists because no real store shape can read one collection's queue and
/// refuse the next - every collection reads the same `sync_queue` file one layer
/// down - and that is exactly why `pending()` must not hand back the rows it
/// gathered before the failure. A caller cannot tell a short list from a
/// complete one, so the short list would be painted as the whole truth.
class ListsThenStopsStore final : public kvp::store::IRecordStore
{
public:
    ListsThenStopsStore(kvp::store::IRecordStore &inner, int readsAllowed)
        : m_inner(inner)
        , m_allowed(readsAllowed)
    {
    }

    kvp::Result<void> upsert(const QString &collection, const QJsonObject &row) override
    {
        return m_inner.upsert(collection, row);
    }
    kvp::Result<void> upsertAll(const QVector<kvp::store::RecordWrite> &writes) override
    {
        return m_inner.upsertAll(writes);
    }
    kvp::Result<QJsonObject> get(const QString &collection, const QString &key) const override
    {
        return m_inner.get(collection, key);
    }
    kvp::Result<QVector<QJsonObject>> list(const QString &collection) const override
    {
        if (m_seen++ >= m_allowed) {
            return kvp::Result<QVector<QJsonObject>>::failure(
                kvp::ErrorCode::Database, QStringLiteral("the queue file stopped part way"));
        }
        return m_inner.list(collection);
    }
    kvp::Result<void> remove(const QString &collection, const QString &key) override
    {
        return m_inner.remove(collection, key);
    }

private:
    kvp::store::IRecordStore &m_inner;
    int m_allowed;
    mutable int m_seen = 0;
};

/// A wire row as the server sends one: an id, a rev, and a field to change.
QJsonObject wireRow(int rev)
{
    QJsonObject row;
    row.insert(QStringLiteral("id"), QStringLiteral("row-1"));
    row.insert(QStringLiteral("rev"), rev);
    row.insert(QStringLiteral("note"), QStringLiteral("before"));
    row.insert(QStringLiteral("other"), QStringLiteral("untouched"));
    return row;
}

} // namespace

class TstWriteQueue : public QObject
{
    Q_OBJECT

private slots:
    void init();

    // WriteProject - reading rev off the wire.
    void aRevOnTheWireIsRead();
    void zeroIsARevAndNotAnAbsence();
    void anUnusableRevIsAbsentRatherThanZero();
    void aNonFiniteRevIsRefusedBeforeItIsNarrowed();
    void theWriteCarriesTheValueItWasChangedFrom();
    void aRowWithNoIdNamesNoRow();

    // WriteQueue - what may leave the device.
    void aTakenWriteIsPendingAndSurvivesTheProcess();
    void aWriteWithNoRevItEverSawIsRefused();
    void anUndeclaredCollectionCannotLeaveTheDevice();
    void anEmptyUuidOrFieldIsRefused();
    void aQueueWithNoDeviceIdRefusesEveryWrite();
    void aStoreThatCannotWriteRefusesRatherThanReportsSuccess();
    void oneUnreadableQueueIsOneReceiptAndNotOnePerCollection();
    void aQueueThatStopsPartWayReportsTheFailureAndNoPartialList();
    void aStoreThatTakesNoWriteAnswersWithNoWriteId();
    void aFieldTheRowDoesNotCarryStatesThatItHadNone();

    // WriteQueue - the envelope over more than one write.
    void aSecondFieldJoinsTheEnvelopeRatherThanReplacingIt();
    void rewritingOneFieldKeepsTheBaseItStartedFrom();
    void aJoiningWriteAgainstADifferentRevIsRefused();
    void twoFieldsOfOneRowShareOneWriteId();

    // WriteQueue - the server's answer.
    void aMergedAnswerDropsTheEnvelope();
    void aConflictLeavesTheContestedFieldsBehind();
    void anAnswerThisBuildCannotReadHoldsTheWriteAndSaysWhy();
    void aWriteDoesNotClobberAnEnvelopeTheServerRefused();
    void settlingAnUndeclaredCollectionIsRefused();
    void settleTellsAnUndeclaredCollectionApartFromAStoreThatFailed();

    // WriteQueue - what this device is still asserting, for a screen to paint.
    void theWaitingValueIsReadableAndUndefinedWhenNothingWaits();

    // WriteQueue - what a transport picks up (I-2).
    void theWaitingEnvelopeIsReadableAsTheWireObject();
    void anUnreadableOrUndeclaredQueueOffersNothingToSend();
    void theCollectionsToDrainAreTheOnesThePackDeclares();

    // WriteQueue - remote apply
    void remoteApplyUpdatesBaseAndRev();
    void remoteApplyWithPendingEditsUpdatesBaseRevButKeepsOverlay();
    void remoteApplyOnAnUndeclaredCollectionChangesNothing();
    void remoteApplyClearsAFieldTheServerNoLongerSends();

private:
    QJsonObject m_pack;
    QString m_synced;
    CollectionRegistry m_registry;
    QTemporaryDir m_dir;
};

void TstWriteQueue::init()
{
    m_pack = TpSyncPack::shippedSyncPack();
    QVERIFY(!m_pack.isEmpty());
    m_synced = TpSyncPack::firstSyncedCollection(m_pack);
    QVERIFY(!m_synced.isEmpty());
    m_registry = SyncedCollections::fromPack(m_pack);
    QVERIFY(m_registry.syncs(m_synced));
    QDir(m_dir.path()).removeRecursively();
    QVERIFY(QDir().mkpath(m_dir.path()));
}

void TstWriteQueue::aRevOnTheWireIsRead()
{
    const std::optional<int> rev = WriteProject::readRev(wireRow(7));
    QVERIFY(rev.has_value());
    QCOMPARE(*rev, 7);
}

// 020 creates `rev` as an optional number, so a row the server has never
// merged really carries 0. Reading that as "no rev" would refuse a write the
// writer is entitled to make.
void TstWriteQueue::zeroIsARevAndNotAnAbsence()
{
    const std::optional<int> rev = WriteProject::readRev(wireRow(0));
    QVERIFY(rev.has_value());
    QCOMPARE(*rev, 0);
}

void TstWriteQueue::anUnusableRevIsAbsentRatherThanZero()
{
    QJsonObject missing = wireRow(3);
    missing.remove(QStringLiteral("rev"));
    QVERIFY(!WriteProject::readRev(missing).has_value());

    QJsonObject null = wireRow(3);
    null.insert(QStringLiteral("rev"), QJsonValue());
    QVERIFY(!WriteProject::readRev(null).has_value());

    QJsonObject text = wireRow(3);
    text.insert(QStringLiteral("rev"), QStringLiteral("3"));
    QVERIFY(!WriteProject::readRev(text).has_value());

    QJsonObject fraction = wireRow(3);
    fraction.insert(QStringLiteral("rev"), 3.5);
    QVERIFY(!WriteProject::readRev(fraction).has_value());

    QJsonObject negative = wireRow(3);
    negative.insert(QStringLiteral("rev"), -1);
    QVERIFY(!WriteProject::readRev(negative).has_value());

    // Wider than the envelope's own int. A truncated rev would name some other
    // row's revision, so it reads as no rev at all.
    QJsonObject huge = wireRow(3);
    huge.insert(QStringLiteral("rev"), 4.0e9);
    QVERIFY(!WriteProject::readRev(huge).has_value());
}

// A double carries three values that are not numbers a rev could ever be, and
// `isDouble()` is true for all three. Infinity in either direction is caught by
// the range and sign tests, but NaN compares false against every bound, so an
// order that tests integrality by casting first reaches `static_cast<int>` with
// a NaN in hand - undefined behaviour, whatever the answer that falls out of it
// happens to be on this compiler. The rev is decided on the double, and the
// cast is reached only by a value already known to be a whole number in range.
//
// QJsonDocument::fromJson cannot parse any of the three (JSON has no literal
// for them), so this is unreachable from the wire and the case is stated
// directly against the function. A second wire - a device file, a pack, a
// QJsonValue built in code - is one insert away from carrying one.
void TstWriteQueue::aNonFiniteRevIsRefusedBeforeItIsNarrowed()
{
    QJsonObject nan = wireRow(3);
    nan.insert(QStringLiteral("rev"), QJsonValue(std::numeric_limits<double>::quiet_NaN()));
    QVERIFY(nan.value(QStringLiteral("rev")).isDouble());
    QVERIFY(std::isnan(nan.value(QStringLiteral("rev")).toDouble()));
    QVERIFY(!WriteProject::readRev(nan).has_value());

    QJsonObject positive = wireRow(3);
    positive.insert(QStringLiteral("rev"), QJsonValue(std::numeric_limits<double>::infinity()));
    QVERIFY(!WriteProject::readRev(positive).has_value());

    QJsonObject negative = wireRow(3);
    negative.insert(QStringLiteral("rev"), QJsonValue(-std::numeric_limits<double>::infinity()));
    QVERIFY(!WriteProject::readRev(negative).has_value());

    // The bound itself is a rev, and one step past it is not. A cast is safe on
    // one side of that line and narrows on the other, so the line is where the
    // decision has to be made rather than after it.
    QJsonObject atMax = wireRow(3);
    atMax.insert(QStringLiteral("rev"), QJsonValue(2147483647.0));
    QCOMPARE(WriteProject::readRev(atMax).value_or(-1), 2147483647);

    QJsonObject pastMax = wireRow(3);
    pastMax.insert(QStringLiteral("rev"), QJsonValue(2147483648.0));
    QVERIFY(!WriteProject::readRev(pastMax).has_value());
}

void TstWriteQueue::theWriteCarriesTheValueItWasChangedFrom()
{
    const FieldWrite write = WriteProject::writeFor(
        m_synced, wireRow(4), QStringLiteral("note"), QJsonValue(QStringLiteral("after")));
    QCOMPARE(write.collection, m_synced);
    QCOMPARE(write.uuid, QStringLiteral("row-1"));
    QCOMPARE(write.field, QStringLiteral("note"));
    QCOMPARE(write.base.toString(), QStringLiteral("before"));
    QCOMPARE(write.value.toString(), QStringLiteral("after"));
    QVERIFY(write.baseRev.has_value());
    QCOMPARE(*write.baseRev, 4);
}

void TstWriteQueue::aRowWithNoIdNamesNoRow()
{
    QJsonObject row = wireRow(4);
    row.remove(QStringLiteral("id"));
    const FieldWrite write = WriteProject::writeFor(
        m_synced, row, QStringLiteral("note"), QJsonValue(QStringLiteral("after")));
    QVERIFY(write.uuid.isEmpty());
}

void TstWriteQueue::aTakenWriteIsPendingAndSurvivesTheProcess()
{
    const FieldWrite write = WriteProject::writeFor(
        m_synced, wireRow(4), QStringLiteral("note"), QJsonValue(QStringLiteral("after")));

    QString writeId;
    {
        DeviceStore store(m_dir.path());
        WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
        writeId = queue.enqueue(write, QStringLiteral("2026-09-28 14:05:00.000Z"));
        QVERIFY(!writeId.isEmpty());
        QVERIFY(queue.lastRefusal().isEmpty());
    }

    // Another store over the same root: the process that made the edit is gone.
    DeviceStore reopened(m_dir.path());
    WriteQueue queue(reopened.records(), m_registry, QStringLiteral("dev-a"));
    const QVector<WriteReceipt> waiting = queue.pending();
    QCOMPARE(waiting.size(), 1);
    QCOMPARE(waiting.at(0).writeId, writeId);
    QCOMPARE(waiting.at(0).state, WriteState::Queued);
    QVERIFY(waiting.at(0).error.code.isEmpty());
}

// The gap this step closed. A hand-built write with no rev used to default to
// 0, and `sync_lib.decideField` calls base_rev == server_rev SEQUENTIAL, so a
// writer that had read nothing would have won a merge on a legacy row.
void TstWriteQueue::aWriteWithNoRevItEverSawIsRefused()
{
    QJsonObject row = wireRow(4);
    row.remove(QStringLiteral("rev"));
    const FieldWrite write = WriteProject::writeFor(
        m_synced, row, QStringLiteral("note"), QJsonValue(QStringLiteral("after")));
    QVERIFY(!write.baseRev.has_value());

    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(queue.enqueue(write).isEmpty());
    QVERIFY(queue.lastRefusal().contains(QStringLiteral("rev")));
    QVERIFY(queue.pending().isEmpty());
}

void TstWriteQueue::anUndeclaredCollectionCannotLeaveTheDevice()
{
    const FieldWrite write = WriteProject::writeFor(
        QStringLiteral("days"), wireRow(4), QStringLiteral("note"),
        QJsonValue(QStringLiteral("after")));

    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(queue.enqueue(write).isEmpty());
    QVERIFY(queue.lastRefusal().contains(QStringLiteral("days")));
    QVERIFY(queue.pending().isEmpty());
}

void TstWriteQueue::anEmptyUuidOrFieldIsRefused()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));

    FieldWrite noUuid = WriteProject::writeFor(
        m_synced, wireRow(4), QStringLiteral("note"), QJsonValue(QStringLiteral("after")));
    noUuid.uuid.clear();
    QVERIFY(queue.enqueue(noUuid).isEmpty());
    QVERIFY(!queue.lastRefusal().isEmpty());

    FieldWrite noField = WriteProject::writeFor(
        m_synced, wireRow(4), QString(), QJsonValue(QStringLiteral("after")));
    QVERIFY(queue.enqueue(noField).isEmpty());
    QVERIFY(!queue.lastRefusal().isEmpty());
    QVERIFY(queue.pending().isEmpty());
}

void TstWriteQueue::aQueueWithNoDeviceIdRefusesEveryWrite()
{
    const FieldWrite write = WriteProject::writeFor(
        m_synced, wireRow(4), QStringLiteral("note"), QJsonValue(QStringLiteral("after")));

    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QString());
    QVERIFY(queue.enqueue(write).isEmpty());
    QVERIFY(queue.lastRefusal().contains(QStringLiteral("device")));
    QVERIFY(queue.pending().isEmpty());
}

// An empty root refuses every call one layer down, which is what a device with
// nowhere to write looks like. The queue must say so rather than answer with a
// writeId for a write that reached no disk - and `pending()` must not answer
// "nothing is waiting", which is the one thing a store it cannot read has not
// told it.
void TstWriteQueue::aStoreThatCannotWriteRefusesRatherThanReportsSuccess()
{
    const FieldWrite write = WriteProject::writeFor(
        m_synced, wireRow(4), QStringLiteral("note"), QJsonValue(QStringLiteral("after")));

    DeviceStore nowhere{QString()};
    WriteQueue queue(nowhere.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(queue.enqueue(write).isEmpty());
    QVERIFY(!queue.lastRefusal().isEmpty());

    const QVector<WriteReceipt> waiting = queue.pending();
    QVERIFY(!waiting.isEmpty());
    for (const WriteReceipt &receipt : waiting) {
        QCOMPARE(receipt.state, WriteState::Rejected);
        QCOMPARE(receipt.error.code, QStringLiteral("queue unreadable"));
        QVERIFY(receipt.writeId.isEmpty());
        QVERIFY(!receipt.error.detail.isEmpty());
    }
    QVERIFY(queue.contested(m_synced, QStringLiteral("row-1")).isEmpty());

    PushResult result;
    result.uuid = QStringLiteral("row-1");
    result.outcome = QStringLiteral("sequential");
    QCOMPARE(queue.settle(m_synced, result).outcome, SettleOutcome::StoreFailed);
}

// D-11. One broken queue file is ONE fact. `pending()` walked the registry and
// appended a receipt per collection, so the three collections the shipped pack
// declares turned a single unreadable file into three "queue unreadable"
// receipts - and every caller of `pending()` in the tree counts them
// (`FrameViewModel`, `TodayViewModel`, `LeaveByViewModel` all paint
// `pending().size()` into the sync chip), so the device reported three writes
// waiting when it could not read one.
void TstWriteQueue::oneUnreadableQueueIsOneReceiptAndNotOnePerCollection()
{
    // More than one collection, or this case proves nothing.
    QVERIFY(m_registry.collections().size() > 1);

    DeviceStore nowhere{QString()};
    WriteQueue queue(nowhere.records(), m_registry, QStringLiteral("dev-a"));

    const QVector<WriteReceipt> waiting = queue.pending();
    QCOMPARE(waiting.size(), 1);
    QCOMPARE(waiting.at(0).state, WriteState::Rejected);
    QCOMPARE(waiting.at(0).error.code, QStringLiteral("queue unreadable"));
    QVERIFY(waiting.at(0).writeId.isEmpty());
    QVERIFY(!waiting.at(0).error.detail.isEmpty());
    // The subject names the read that failed, so a log can point at something.
    QVERIFY(m_registry.collections().contains(waiting.at(0).error.subject));
}

// The other half of D-11: the rows gathered before the failure go with it.
// `pending()` promises everything this device is still holding, and a caller
// cannot tell a short list from a complete one - so a queued receipt beside an
// unreadable one would be painted as the whole truth.
void TstWriteQueue::aQueueThatStopsPartWayReportsTheFailureAndNoPartialList()
{
    DeviceStore store(m_dir.path());
    {
        WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
        QVERIFY(!queue.enqueue(WriteProject::writeFor(m_synced, wireRow(4),
                                                      QStringLiteral("note"),
                                                      QJsonValue(QStringLiteral("after"))))
                     .isEmpty());
        QCOMPARE(queue.pending().size(), 1);
        QCOMPARE(queue.pending().at(0).state, WriteState::Queued);
    }

    // `pending()` and `held()` are one read each, so the first collection is
    // read in full and the second one fails.
    ListsThenStopsStore stopping(store.records(), 2);
    WriteQueue queue(stopping, m_registry, QStringLiteral("dev-a"));

    const QVector<WriteReceipt> waiting = queue.pending();
    QCOMPARE(waiting.size(), 1);
    QCOMPARE(waiting.at(0).state, WriteState::Rejected);
    QCOMPARE(waiting.at(0).error.code, QStringLiteral("queue unreadable"));
    QVERIFY(waiting.at(0).writeId.isEmpty());
    QCOMPARE(waiting.at(0).error.detail, QStringLiteral("the queue file stopped part way"));
    QCOMPARE(waiting.at(0).error.subject, m_registry.collections().at(1));
}

void TstWriteQueue::aStoreThatTakesNoWriteAnswersWithNoWriteId()
{
    ReadableUnwritableStore store;
    WriteQueue queue(store, m_registry, QStringLiteral("dev-a"));
    const FieldWrite write = WriteProject::writeFor(
        m_synced, wireRow(4), QStringLiteral("note"), QJsonValue(QStringLiteral("after")));
    QVERIFY(queue.enqueue(write).isEmpty());
    QCOMPARE(queue.lastRefusal(), QStringLiteral("no space left"));
}

// `kvp::sync::ToJson` drops an Undefined value out of the object, so a base
// left Undefined would reach the server as a write that stated no base at all -
// and 6.9 merges on exactly that value.
void TstWriteQueue::aFieldTheRowDoesNotCarryStatesThatItHadNone()
{
    const FieldWrite write = WriteProject::writeFor(
        m_synced, wireRow(4), QStringLiteral("nothing_here"),
        QJsonValue(QStringLiteral("new")));
    QVERIFY(!write.base.isUndefined());
    QVERIFY(write.base.isNull());
}

// kvp::sync::OfflineQueue::enqueue REPLACES the envelope waiting for a row.
// Without the merge below, changing a second field would silently drop the
// first field's edit and the writer would never learn it had gone.
void TstWriteQueue::aSecondFieldJoinsTheEnvelopeRatherThanReplacingIt()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    const QJsonObject row = wireRow(4);

    QVERIFY(!queue.enqueue(WriteProject::writeFor(m_synced, row, QStringLiteral("note"),
                                                  QJsonValue(QStringLiteral("after"))))
                 .isEmpty());
    QVERIFY(!queue.enqueue(WriteProject::writeFor(m_synced, row, QStringLiteral("other"),
                                                  QJsonValue(QStringLiteral("changed"))))
                 .isEmpty());

    kvp::sync::OfflineQueue raw(store.records(), m_registry);
    const auto waiting = raw.pending(m_synced);
    QVERIFY(waiting.ok());
    QCOMPARE(waiting.value().size(), 1);
    const kvp::sync::PushEnvelope envelope = waiting.value().at(0);
    QCOMPARE(envelope.changed.size(), 2);
    QCOMPARE(envelope.changed.value(QStringLiteral("note")).value.toString(),
             QStringLiteral("after"));
    QCOMPARE(envelope.changed.value(QStringLiteral("note")).base.toString(),
             QStringLiteral("before"));
    QCOMPARE(envelope.changed.value(QStringLiteral("other")).value.toString(),
             QStringLiteral("changed"));
    QCOMPARE(envelope.baseRev, 4);
    QCOMPARE(envelope.deviceId, QStringLiteral("dev-a"));
}

// The base is what the SERVER last showed this writer, not what the screen
// showed a moment ago. Two local edits in a row are one edit to merge.
void TstWriteQueue::rewritingOneFieldKeepsTheBaseItStartedFrom()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    const QJsonObject row = wireRow(4);

    queue.enqueue(WriteProject::writeFor(m_synced, row, QStringLiteral("note"),
                                         QJsonValue(QStringLiteral("first"))));

    QJsonObject local = row;
    local.insert(QStringLiteral("note"), QStringLiteral("first"));
    queue.enqueue(WriteProject::writeFor(m_synced, local, QStringLiteral("note"),
                                         QJsonValue(QStringLiteral("second"))));

    kvp::sync::OfflineQueue raw(store.records(), m_registry);
    const auto waiting = raw.pending(m_synced);
    QVERIFY(waiting.ok());
    QCOMPARE(waiting.value().size(), 1);
    const kvp::sync::FieldChange note =
        waiting.value().at(0).changed.value(QStringLiteral("note"));
    QCOMPARE(note.value.toString(), QStringLiteral("second"));
    QCOMPARE(note.base.toString(), QStringLiteral("before"));
}

// One envelope carries ONE base_rev for the whole row, and `sync_lib.decideField`
// reads base_rev == server_rev as SEQUENTIAL and applies every field of it
// WITHOUT looking at a base. So a field that joined the waiting envelope while
// carrying a different rev would be applied against a revision its own writer
// never saw - the same fail-open this step closed for a write with no rev at
// all, one path along. Both directions are refused, because there is no sound
// rebase: the fields already waiting state what they were changed from at the
// rev they were read at, and no rev makes all of them true at once.
void TstWriteQueue::aJoiningWriteAgainstADifferentRevIsRefused()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));

    QVERIFY(!queue.enqueue(WriteProject::writeFor(m_synced, wireRow(5),
                                                  QStringLiteral("note"),
                                                  QJsonValue(QStringLiteral("after"))))
                 .isEmpty());

    // Older: the row as last-good remembers it, which is what the source ladder
    // serves the moment a live fetch drops away with an envelope still waiting.
    QVERIFY(queue.enqueue(WriteProject::writeFor(m_synced, wireRow(3),
                                                 QStringLiteral("other"),
                                                 QJsonValue(QStringLiteral("stale"))))
                .isEmpty());
    QVERIFY(queue.lastRefusal().contains(QStringLiteral("rev")));

    // Newer: another device merged the row while this one held its edit.
    QVERIFY(queue.enqueue(WriteProject::writeFor(m_synced, wireRow(7),
                                                 QStringLiteral("other"),
                                                 QJsonValue(QStringLiteral("fresh"))))
                .isEmpty());
    QVERIFY(queue.lastRefusal().contains(QStringLiteral("rev")));

    kvp::sync::OfflineQueue raw(store.records(), m_registry);
    const auto waiting = raw.pending(m_synced);
    QVERIFY(waiting.ok());
    QCOMPARE(waiting.value().size(), 1);
    const kvp::sync::PushEnvelope envelope = waiting.value().at(0);
    QCOMPARE(envelope.baseRev, 5);
    QCOMPARE(envelope.changed.size(), 1);
    QVERIFY(!envelope.changed.contains(QStringLiteral("other")));
}

void TstWriteQueue::twoFieldsOfOneRowShareOneWriteId()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    const QJsonObject row = wireRow(4);

    const QString first = queue.enqueue(WriteProject::writeFor(
        m_synced, row, QStringLiteral("note"), QJsonValue(QStringLiteral("after"))));
    const QString second = queue.enqueue(WriteProject::writeFor(
        m_synced, row, QStringLiteral("other"), QJsonValue(QStringLiteral("changed"))));
    QCOMPARE(first, second);
    QCOMPARE(first, WriteQueue::writeIdFor(m_synced, QStringLiteral("row-1")));
    QCOMPARE(queue.pending().size(), 1);
}

void TstWriteQueue::aMergedAnswerDropsTheEnvelope()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    queue.enqueue(WriteProject::writeFor(m_synced, wireRow(4), QStringLiteral("note"),
                                         QJsonValue(QStringLiteral("after"))));
    QCOMPARE(queue.pending().size(), 1);

    PushResult result;
    result.uuid = QStringLiteral("row-1");
    result.outcome = QStringLiteral("sequential");
    result.applied = QStringList{QStringLiteral("note")};
    QCOMPARE(queue.settle(m_synced, result).outcome, SettleOutcome::Settled);
    QVERIFY(queue.pending().isEmpty());
    QVERIFY(queue.contested(m_synced, QStringLiteral("row-1")).isEmpty());
}

void TstWriteQueue::aConflictLeavesTheContestedFieldsBehind()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    queue.enqueue(WriteProject::writeFor(m_synced, wireRow(4), QStringLiteral("note"),
                                         QJsonValue(QStringLiteral("after"))));

    PushResult result;
    result.uuid = QStringLiteral("row-1");
    result.outcome = QStringLiteral("conflict");
    result.contested = QStringList{QStringLiteral("note")};
    QCOMPARE(queue.settle(m_synced, result).outcome, SettleOutcome::Settled);
    QVERIFY(queue.pending().isEmpty());
    QCOMPARE(queue.contested(m_synced, QStringLiteral("row-1")),
             QStringList{QStringLiteral("note")});
    QVERIFY(queue.contested(QStringLiteral("days"), QStringLiteral("row-1")).isEmpty());
}

// missing, forbidden, or a word a newer server invented. Holding names the
// reason; dropping loses the write with nothing to point at.
void TstWriteQueue::anAnswerThisBuildCannotReadHoldsTheWriteAndSaysWhy()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    const QString writeId =
        queue.enqueue(WriteProject::writeFor(m_synced, wireRow(4), QStringLiteral("note"),
                                             QJsonValue(QStringLiteral("after"))));

    PushResult result;
    result.uuid = QStringLiteral("row-1");
    result.outcome = QStringLiteral("forbidden");
    QCOMPARE(queue.settle(m_synced, result).outcome, SettleOutcome::Settled);

    const QVector<WriteReceipt> waiting = queue.pending();
    QCOMPARE(waiting.size(), 1);
    QCOMPARE(waiting.at(0).writeId, writeId);
    QCOMPARE(waiting.at(0).state, WriteState::Rejected);
    QCOMPARE(waiting.at(0).error.code, QStringLiteral("forbidden"));
    QCOMPARE(waiting.at(0).error.subject, m_synced);
}

// `OfflineQueue` keys its queue on collection|uuid, so a held envelope and a
// new one for the same row are the same store row. Held is what the library
// does INSTEAD of dropping a write it could not send - "dropping it loses the
// write with nothing to point at" - and a fresh envelope written over it does
// exactly that dropping, taking the server's reason with it and reporting
// Queued where the writer had been told Rejected. The row has to be dealt with
// before it takes another write.
void TstWriteQueue::aWriteDoesNotClobberAnEnvelopeTheServerRefused()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    const QString writeId =
        queue.enqueue(WriteProject::writeFor(m_synced, wireRow(4), QStringLiteral("note"),
                                             QJsonValue(QStringLiteral("after"))));
    QVERIFY(!writeId.isEmpty());

    PushResult result;
    result.uuid = QStringLiteral("row-1");
    result.outcome = QStringLiteral("forbidden");
    QCOMPARE(queue.settle(m_synced, result).outcome, SettleOutcome::Settled);

    QVERIFY(queue.enqueue(WriteProject::writeFor(m_synced, wireRow(4),
                                                 QStringLiteral("other"),
                                                 QJsonValue(QStringLiteral("changed"))))
                .isEmpty());
    QVERIFY(queue.lastRefusal().contains(QStringLiteral("forbidden")));

    const QVector<WriteReceipt> waiting = queue.pending();
    QCOMPARE(waiting.size(), 1);
    QCOMPARE(waiting.at(0).writeId, writeId);
    QCOMPARE(waiting.at(0).state, WriteState::Rejected);
    QCOMPARE(waiting.at(0).error.code, QStringLiteral("forbidden"));

    // It blocks THAT row and no other: a held envelope is one row's trouble.
    QJsonObject other = wireRow(4);
    other.insert(QStringLiteral("id"), QStringLiteral("row-2"));
    QVERIFY(!queue.enqueue(WriteProject::writeFor(m_synced, other, QStringLiteral("note"),
                                                  QJsonValue(QStringLiteral("after"))))
                 .isEmpty());
}

void TstWriteQueue::settlingAnUndeclaredCollectionIsRefused()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    PushResult result;
    result.uuid = QStringLiteral("row-1");
    result.outcome = QStringLiteral("sequential");
    const SettleResult settled = queue.settle(QStringLiteral("days"), result);
    QCOMPARE(settled.outcome, SettleOutcome::NotSynced);
    // No store was asked, so there is no store sentence to carry.
    QVERIFY(settled.detail.isEmpty());
}

// D-13. Two different facts were arriving as one `false`. Nothing declares
// `days` as a synced collection, so that call is a mistake in the caller's own
// source and no store was ever asked; a store that would not take the answer is
// this device's disk, the answer is still unapplied, and the fix is a retry or
// a report, not an edit. A caller handed one bool cannot tell them apart, so it
// must either retry a call that will never work or drop an answer it should
// have kept.
void TstWriteQueue::settleTellsAnUndeclaredCollectionApartFromAStoreThatFailed()
{
    DeviceStore nowhere{QString()};
    WriteQueue queue(nowhere.records(), m_registry, QStringLiteral("dev-a"));

    PushResult result;
    result.uuid = QStringLiteral("row-1");
    result.outcome = QStringLiteral("sequential");

    const SettleResult undeclared = queue.settle(QStringLiteral("days"), result);
    const SettleResult broken = queue.settle(m_synced, result);

    // The two failures are different answers, and neither is the success.
    QVERIFY(undeclared.outcome != broken.outcome);
    QCOMPARE(undeclared.outcome, SettleOutcome::NotSynced);
    QCOMPARE(broken.outcome, SettleOutcome::StoreFailed);
    QVERIFY(undeclared.outcome != SettleOutcome::Settled);
    QVERIFY(broken.outcome != SettleOutcome::Settled);

    // Only the store failure carries a sentence, and it is the store's own
    // rather than one written here - a caller reporting it has something to
    // point at, and a caller that got `NotSynced` has nothing to report.
    QVERIFY(!broken.detail.isEmpty());
    QVERIFY(undeclared.detail.isEmpty());

    // Fail-closed by construction: a result nobody assigned says nothing landed.
    QCOMPARE(SettleResult{}.outcome, SettleOutcome::NotSynced);
}

// D-1. A screen has to paint what this device wrote, not what the server last
// said, while the write is still waiting - and it must do it by asking the
// queue rather than keeping a second copy of the write beside it, which is the
// hand-rolled optimistic list D-1 deleted from the packing channel.
void TstWriteQueue::theWaitingValueIsReadableAndUndefinedWhenNothingWaits()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));

    // Nothing queued yet: undefined, and not the Null a cleared field would be.
    const QJsonValue before =
        queue.pendingValue(m_synced, QStringLiteral("row-1"), QStringLiteral("note"));
    QVERIFY(before.isUndefined());

    QVERIFY(!queue.enqueue(WriteProject::writeFor(m_synced, wireRow(2), QStringLiteral("note"),
                                                  QJsonValue(QStringLiteral("after"))))
                 .isEmpty());
    QCOMPARE(queue.pendingValue(m_synced, QStringLiteral("row-1"), QStringLiteral("note"))
                 .toString(),
             QStringLiteral("after"));

    // A row this device is not holding, a field it never wrote, and a
    // collection nothing declares all answer the same way: nothing is waiting.
    QVERIFY(queue.pendingValue(m_synced, QStringLiteral("row-9"), QStringLiteral("note"))
                .isUndefined());
    QVERIFY(queue.pendingValue(m_synced, QStringLiteral("row-1"), QStringLiteral("other"))
                .isUndefined());
    QVERIFY(queue.pendingValue(QStringLiteral("days"), QStringLiteral("row-1"),
                               QStringLiteral("kind"))
                .isUndefined());

    // A store that cannot be read says nothing is waiting rather than guessing,
    // and the caller falls back to the server's answer.
    DeviceStore nowhere{QString()};
    WriteQueue blind(nowhere.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(blind.pendingValue(m_synced, QStringLiteral("row-1"), QStringLiteral("note"))
                .isUndefined());
}

// I-2. `pending()` answers a screen ("how many writes am I holding"); a
// transport needs the envelopes themselves. It reads them here rather than
// building its own from the row it happens to have, because the envelope on
// disk carries the base and the rev the WRITER saw - which is the whole of what
// makes the server's answer a merge rather than an overwrite.
void TstWriteQueue::theWaitingEnvelopeIsReadableAsTheWireObject()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(queue.outbound(m_synced).isEmpty());

    QVERIFY(!queue
                 .enqueue(WriteProject::writeFor(m_synced, wireRow(4), QStringLiteral("note"),
                                                 QJsonValue(QStringLiteral("after"))),
                          QStringLiteral("2026-09-28 14:05:00.000Z"))
                 .isEmpty());

    const QVector<QJsonObject> rows = queue.outbound(m_synced);
    QCOMPARE(rows.size(), 1);
    const QJsonObject row = rows.at(0);
    QCOMPARE(row.value(QStringLiteral("uuid")).toString(), QStringLiteral("row-1"));
    QCOMPARE(row.value(QStringLiteral("base_rev")).toInt(), 4);
    QCOMPARE(row.value(QStringLiteral("device_id")).toString(), QStringLiteral("dev-a"));
    QCOMPARE(row.value(QStringLiteral("updated_at")).toString(),
             QStringLiteral("2026-09-28 14:05:00.000Z"));
    const QJsonObject changed = row.value(QStringLiteral("changed")).toObject();
    const QJsonObject note = changed.value(QStringLiteral("note")).toObject();
    QCOMPARE(note.value(QStringLiteral("value")).toString(), QStringLiteral("after"));
    QCOMPARE(note.value(QStringLiteral("base")).toString(), QStringLiteral("before"));

    // The keys are the library's, never this file's: a rename on either side
    // merges nothing and looks like it worked.
    for (const QString &key : kvp::sync::EnvelopeKeys())
        QVERIFY2(row.contains(key), qPrintable(key));

    // Settled, and there is nothing left to send.
    kvp::sync::PushResult answer;
    answer.uuid = QStringLiteral("row-1");
    answer.outcome = QStringLiteral("sequential");
    answer.applied = QStringList{QStringLiteral("note")};
    QCOMPARE(queue.settle(m_synced, answer).outcome, SettleOutcome::Settled);
    QVERIFY(queue.outbound(m_synced).isEmpty());
}

void TstWriteQueue::anUnreadableOrUndeclaredQueueOffersNothingToSend()
{
    // Fail-closed: a store this device cannot read offers nothing rather than
    // an envelope it made up, and a collection nothing declares is not sent at
    // all - the same refusal `enqueue` makes, on the way out.
    DeviceStore nowhere{QString()};
    WriteQueue blind(nowhere.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(blind.outbound(m_synced).isEmpty());

    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(queue.outbound(QStringLiteral("days")).isEmpty());
}

void TstWriteQueue::theCollectionsToDrainAreTheOnesThePackDeclares()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    QCOMPARE(queue.collections(), m_registry.collections());
    QVERIFY(queue.collections().contains(m_synced));
    QVERIFY(!queue.collections().contains(QStringLiteral("days")));
}

void TstWriteQueue::remoteApplyUpdatesBaseAndRev()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));

    QJsonObject remoteValues;
    remoteValues.insert(QStringLiteral("id"), QStringLiteral("row-1"));
    remoteValues.insert(QStringLiteral("note"), QStringLiteral("remote-note"));
    
    queue.applyRemote(m_synced, QStringLiteral("row-1"), 8, remoteValues);

    QCOMPARE(queue.baseRev(m_synced, QStringLiteral("row-1")), 8);
    QCOMPARE(queue.baseValues(m_synced, QStringLiteral("row-1")).value(QStringLiteral("note")).toString(), QStringLiteral("remote-note"));

    QVERIFY(queue.pendingValue(m_synced, QStringLiteral("row-1"), QStringLiteral("note")).isUndefined());
}

void TstWriteQueue::remoteApplyWithPendingEditsUpdatesBaseRevButKeepsOverlay()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    const QJsonObject row = wireRow(4);

    queue.enqueue(WriteProject::writeFor(m_synced, row, QStringLiteral("note"),
                                         QJsonValue(QStringLiteral("local-edit"))));

    QCOMPARE(queue.pendingValue(m_synced, QStringLiteral("row-1"), QStringLiteral("note")).toString(), QStringLiteral("local-edit"));

    QJsonObject remoteValues;
    remoteValues.insert(QStringLiteral("id"), QStringLiteral("row-1"));
    remoteValues.insert(QStringLiteral("note"), QStringLiteral("remote-note"));
    
    queue.applyRemote(m_synced, QStringLiteral("row-1"), 8, remoteValues);

    QCOMPARE(queue.pendingValue(m_synced, QStringLiteral("row-1"), QStringLiteral("note")).toString(), QStringLiteral("local-edit"));

    kvp::sync::OfflineQueue raw(store.records(), m_registry);
    const auto waiting = raw.pending(m_synced);
    QVERIFY(waiting.ok());
    QCOMPARE(waiting.value().size(), 1);
    const kvp::sync::PushEnvelope envelope = waiting.value().at(0);
    QCOMPARE(envelope.baseRev, 8);
    QCOMPARE(envelope.changed.value(QStringLiteral("note")).base.toString(), QStringLiteral("remote-note"));
}

void TstWriteQueue::remoteApplyOnAnUndeclaredCollectionChangesNothing()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    queue.applyRemote(QStringLiteral("days"), QStringLiteral("row-1"), 3, QJsonObject());
    QCOMPARE(queue.baseRev(QStringLiteral("days"), QStringLiteral("row-1")), 0);
}

void TstWriteQueue::remoteApplyClearsAFieldTheServerNoLongerSends()
{
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    queue.enqueue(WriteProject::writeFor(m_synced, wireRow(4), QStringLiteral("note"),
                                         QJsonValue(QStringLiteral("local-edit"))));

    QJsonObject remoteValues;
    remoteValues.insert(QStringLiteral("id"), QStringLiteral("row-1"));
    queue.applyRemote(m_synced, QStringLiteral("row-1"), 9, remoteValues);

    kvp::sync::OfflineQueue raw(store.records(), m_registry);
    const auto waiting = raw.pending(m_synced);
    QVERIFY(waiting.ok());
    QCOMPARE(waiting.value().size(), 1);
    QVERIFY(waiting.value().at(0).changed.value(QStringLiteral("note")).base.isNull());
}

QTEST_MAIN(TstWriteQueue)
#include "tst_write_queue.moc"
