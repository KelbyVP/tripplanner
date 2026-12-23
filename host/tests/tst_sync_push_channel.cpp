// The half of TDD 01 step 3.6 the queue could not have: something that CARRIES
// an envelope to a server and applies the answer (I-2).
//
// `WriteQueue` is durable and transport-free by design - that is what lets the
// whole of section 6.9 pass 1 be tested without a socket. The consequence,
// until this class, was that a Pack tap was written to disk and stayed there:
// `ArtworkSession` installed no queue at all, so `canEditChecklist()` was false
// and the screen was read-only. This suite is the seam between the two.
//
// Every case here is about what happens to the WRITE, because the write is the
// thing that must not be lost: a send that never left, a server that refused,
// an answer this build cannot read, and a reconnect.

#include "AssetChannel.h"
#include "PushTokenChannel.h"
#include "SyncPushChannel.h"
#include "TpSyncPack.h"
#include "fake/FakeArtworkTransport.h"
#include "store/DeviceStore.h"
#include "sync/SyncedCollections.h"
#include "sync/WriteProject.h"
#include "sync/WriteQueue.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using kvp::sync::CollectionRegistry;

namespace {

const QString kPushPath = QStringLiteral("/api/tp/sync/push");
const QString kHost = QStringLiteral("http://tp.test");

/// A plan row as the packing channel reads it off the wire: the id the write
/// names, and the `rev` the merge is decided against.
QJsonObject planRow(int rev)
{
    QJsonObject states;
    states.insert(QStringLiteral("i1"), QStringLiteral("owned"));
    QJsonObject row;
    row.insert(QStringLiteral("id"), QStringLiteral("p1"));
    row.insert(QStringLiteral("rev"), rev);
    row.insert(QStringLiteral("item_states"), states);
    return row;
}

QJsonObject packedStates()
{
    QJsonObject states;
    states.insert(QStringLiteral("i1"), QStringLiteral("packed"));
    return states;
}

/// `{collection, results:[...]}` - the body the push route answers with.
ArtworkReply answer(const QString &collection, const QString &outcome,
                    const QStringList &applied, const QStringList &contested = {},
                    const QString &uuid = QStringLiteral("p1"))
{
    QJsonObject result;
    result.insert(QStringLiteral("uuid"), uuid);
    result.insert(QStringLiteral("outcome"), outcome);
    result.insert(QStringLiteral("applied"), QJsonArray::fromStringList(applied));
    result.insert(QStringLiteral("contested"), QJsonArray::fromStringList(contested));
    QJsonArray results;
    results.append(result);
    QJsonObject body;
    body.insert(QStringLiteral("collection"), collection);
    body.insert(QStringLiteral("results"), results);
    ArtworkReply reply;
    reply.status = 200;
    reply.body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    return reply;
}

} // namespace

class TstSyncPushChannel : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void nothingWaitingSendsNothing();
    void aQueuedEnvelopeIsPostedToThePushRoute();
    void theServersAnswerSettlesTheQueue();
    void aSendThatNeverLandedKeepsTheWriteAndGoesAgainOnReconnect();
    void aRowTheServerRefusedIsHeldWithItsReasonAndNotSentAgain();
    void withNoTokenOrNoUrlNothingIsSentAndNothingIsLost();
    void ananswerThisBuildCannotReadKeepsTheWrite();
    void ananswerForARowThisDeviceIsNotHoldingIsReported();
    void aFailedStatusIsNotSettledEvenWhenItsBodyLooksLikeAnAnswer();
    void aSecondFlushWhileTheFirstIsInFlightSendsNothingTwice();
    void aFailureOnOneCollectionSurvivesASiblingsCleanAnswer();
    void pushPropagatesRegisteredDeviceId();
    void addSettledHookChainsMultipleCallbacksWithoutOverwriting();
    void pushTokenChannelRegistersAndRotatesFcmToken();

private:
    QString queueWrite(WriteQueue &queue, int rev);
    QString queueTokenWrite(WriteQueue &queue);

    QJsonObject m_pack;
    QString m_synced;
    CollectionRegistry m_registry;
    QTemporaryDir m_dir;
};

void TstSyncPushChannel::init()
{
    m_pack = TpSyncPack::shippedSyncPack();
    QVERIFY(!m_pack.isEmpty());
    m_synced = QStringLiteral("packing_plans");
    m_registry = SyncedCollections::fromPack(m_pack);
    QVERIFY(m_registry.syncs(m_synced));
    QDir(m_dir.path()).removeRecursively();
    QVERIFY(QDir().mkpath(m_dir.path()));
}

QString TstSyncPushChannel::queueWrite(WriteQueue &queue, int rev)
{
    const FieldWrite write =
        WriteProject::writeFor(m_synced, planRow(rev), QStringLiteral("item_states"),
                               QJsonValue(packedStates()));
    return queue.enqueue(write, QStringLiteral("2026-09-28 14:05:00.000Z"));
}

/// A write on the pack's SECOND synced collection. Nothing on this device
/// writes a `push_tokens` row today, and that is the point: what a flush drains
/// is the registry's list, not the one collection a screen happens to use.
QString TstSyncPushChannel::queueTokenWrite(WriteQueue &queue)
{
    QJsonObject row;
    row.insert(QStringLiteral("id"), QStringLiteral("t1"));
    row.insert(QStringLiteral("rev"), 2);
    row.insert(QStringLiteral("token"), QStringLiteral("old"));
    return queue.enqueue(WriteProject::writeFor(QStringLiteral("push_tokens"), row,
                                                QStringLiteral("token"),
                                                QJsonValue(QStringLiteral("new"))),
                         QStringLiteral("2026-09-28 14:06:00.000Z"));
}

void TstSyncPushChannel::nothingWaitingSendsNothing()
{
    FakeArtworkTransport fake;
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    SyncPushChannel push(fake, [] { return QStringLiteral("tok"); });
    push.setBaseUrl(kHost);
    push.setQueue(&queue);

    push.flush();
    QCOMPARE(fake.calls().size(), 0);
    QVERIFY(push.lastError().isEmpty());
}

void TstSyncPushChannel::aQueuedEnvelopeIsPostedToThePushRoute()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"), kPushPath,
                answer(m_synced, QStringLiteral("sequential"),
                       QStringList{QStringLiteral("item_states")}));
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(!queueWrite(queue, 4).isEmpty());

    SyncPushChannel push(fake, [] { return QStringLiteral("tok"); });
    push.setBaseUrl(kHost);
    push.setQueue(&queue);
    push.flush();

    QCOMPARE(fake.count(QStringLiteral("POST"), kPushPath), 1);
    const ArtworkCall call = fake.calls().at(0);
    QCOMPARE(call.bearer, QStringLiteral("tok"));
    const QJsonObject body = QJsonDocument::fromJson(call.json).object();
    QCOMPARE(body.value(QStringLiteral("collection")).toString(), m_synced);
    const QJsonArray rows = body.value(QStringLiteral("rows")).toArray();
    QCOMPARE(rows.size(), 1);
    const QJsonObject envelope = rows.at(0).toObject();
    QCOMPARE(envelope.value(QStringLiteral("uuid")).toString(), QStringLiteral("p1"));
    QCOMPARE(envelope.value(QStringLiteral("base_rev")).toInt(), 4);
    // The base travels with the value. Without it the server can only overwrite,
    // which product-spec 13.2 forbids.
    const QJsonObject changed = envelope.value(QStringLiteral("changed")).toObject();
    const QJsonObject field = changed.value(QStringLiteral("item_states")).toObject();
    QCOMPARE(field.value(QStringLiteral("value")).toObject(), packedStates());
    QCOMPARE(field.value(QStringLiteral("base")).toObject().value(QStringLiteral("i1"))
                 .toString(),
             QStringLiteral("owned"));

    // The one collection with something waiting, and no request for the others.
    QCOMPARE(fake.calls().size(), 1);
}

void TstSyncPushChannel::theServersAnswerSettlesTheQueue()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"), kPushPath,
                answer(m_synced, QStringLiteral("sequential"),
                       QStringList{QStringLiteral("item_states")}));
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(!queueWrite(queue, 4).isEmpty());
    QCOMPARE(queue.pending().size(), 1);

    SyncPushChannel push(fake, [] { return QStringLiteral("tok"); });
    push.setBaseUrl(kHost);
    push.setQueue(&queue);
    push.flush();

    QTRY_COMPARE(queue.pending().size(), 0);
    QVERIFY(push.lastError().isEmpty());

    // Settled means settled: a second flush has nothing to send.
    push.flush();
    QCOMPARE(fake.count(QStringLiteral("POST"), kPushPath), 1);
}

void TstSyncPushChannel::aSendThatNeverLandedKeepsTheWriteAndGoesAgainOnReconnect()
{
    FakeArtworkTransport fake;
    ArtworkReply offline;
    offline.status = 0;
    offline.error = QStringLiteral("host unreachable");
    fake.scriptOnce(QStringLiteral("POST"), kPushPath, offline);
    fake.script(QStringLiteral("POST"), kPushPath,
                answer(m_synced, QStringLiteral("sequential"),
                       QStringList{QStringLiteral("item_states")}));

    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(!queueWrite(queue, 4).isEmpty());

    SyncPushChannel push(fake, [] { return QStringLiteral("tok"); });
    push.setBaseUrl(kHost);
    push.setQueue(&queue);

    // Mid-Atlantic: the tap is made, the send fails, and the write is still
    // this device's to carry.
    push.flush();
    QTRY_VERIFY(!push.lastError().isEmpty());
    QCOMPARE(queue.pending().size(), 1);
    QCOMPARE(queue.pending().at(0).state, WriteState::Queued);

    // Back in range.
    push.flush();
    QTRY_COMPARE(queue.pending().size(), 0);
    QCOMPARE(fake.count(QStringLiteral("POST"), kPushPath), 2);
    QVERIFY(push.lastError().isEmpty());
}

void TstSyncPushChannel::aRowTheServerRefusedIsHeldWithItsReasonAndNotSentAgain()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"), kPushPath,
                answer(m_synced, QStringLiteral("forbidden"), QStringList()));
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(!queueWrite(queue, 4).isEmpty());

    SyncPushChannel push(fake, [] { return QStringLiteral("tok"); });
    push.setBaseUrl(kHost);
    push.setQueue(&queue);
    push.flush();

    // Held, not dropped: the write is still visible, and it says why. The wait
    // is on the STATE, not on the count - the envelope is in the list from the
    // moment it was queued, so a wait on the size would pass before the answer
    // had been applied at all.
    QTRY_COMPARE(queue.pending().at(0).state, WriteState::Rejected);
    QCOMPARE(queue.pending().size(), 1);
    QCOMPARE(queue.pending().at(0).error.code, QStringLiteral("forbidden"));

    // And not asked again - the server already answered that question.
    push.flush();
    QCOMPARE(fake.count(QStringLiteral("POST"), kPushPath), 1);
}

void TstSyncPushChannel::withNoTokenOrNoUrlNothingIsSentAndNothingIsLost()
{
    FakeArtworkTransport fake;
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(!queueWrite(queue, 4).isEmpty());

    SyncPushChannel noToken(fake, [] { return QString(); });
    noToken.setBaseUrl(kHost);
    noToken.setQueue(&queue);
    noToken.flush();
    QCOMPARE(fake.calls().size(), 0);
    QVERIFY(!noToken.lastError().isEmpty());
    QCOMPARE(queue.pending().size(), 1);

    SyncPushChannel noUrl(fake, [] { return QStringLiteral("tok"); });
    noUrl.setQueue(&queue);
    noUrl.flush();
    QCOMPARE(fake.calls().size(), 0);
    QVERIFY(!noUrl.lastError().isEmpty());
    QCOMPARE(queue.pending().size(), 1);

    // No queue at all is the same answer, and not a crash.
    SyncPushChannel noQueue(fake, [] { return QStringLiteral("tok"); });
    noQueue.setBaseUrl(kHost);
    noQueue.flush();
    QCOMPARE(fake.calls().size(), 0);
}

void TstSyncPushChannel::ananswerThisBuildCannotReadKeepsTheWrite()
{
    FakeArtworkTransport fake;
    ArtworkReply garbled;
    garbled.status = 200;
    garbled.body = QByteArrayLiteral("<html>proxy</html>");
    fake.script(QStringLiteral("POST"), kPushPath, garbled);

    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(!queueWrite(queue, 4).isEmpty());

    SyncPushChannel push(fake, [] { return QStringLiteral("tok"); });
    push.setBaseUrl(kHost);
    push.setQueue(&queue);
    push.flush();

    // A body with no results is not "everything landed". The write stays.
    QTRY_VERIFY(!push.lastError().isEmpty());
    QCOMPARE(queue.pending().size(), 1);
    QCOMPARE(queue.pending().at(0).state, WriteState::Queued);
}

// A 200 that names a row this device is not holding - a replayed answer, or one
// meant for another device's envelope. There is nothing on disk for a `held`
// outcome to mark, so the queue refuses to record it, and that refusal is the
// caller's to see: swallowing it would report a clean flush while the answer
// went nowhere. The write that IS waiting is untouched by the other row's
// answer and goes out again on the next flush.
void TstSyncPushChannel::ananswerForARowThisDeviceIsNotHoldingIsReported()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"), kPushPath,
                answer(m_synced, QStringLiteral("forbidden"), QStringList(), {},
                       QStringLiteral("a-row-this-device-never-sent")));
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(!queueWrite(queue, 4).isEmpty());

    SyncPushChannel push(fake, [] { return QStringLiteral("tok"); });
    push.setBaseUrl(kHost);
    push.setQueue(&queue);
    push.flush();

    QTRY_VERIFY(!push.lastError().isEmpty());
    QCOMPARE(queue.pending().size(), 1);
    QCOMPARE(queue.pending().at(0).state, WriteState::Queued);
}

// The status is read before the body, and it has to be: a 500 or a 502 from
// something between here and the server can carry any bytes at all, including
// an echo of the push that was sent. Settling on those would drop a write the
// merge route never saw.
void TstSyncPushChannel::aFailedStatusIsNotSettledEvenWhenItsBodyLooksLikeAnAnswer()
{
    FakeArtworkTransport fake;
    ArtworkReply refused =
        answer(m_synced, QStringLiteral("sequential"), QStringList{QStringLiteral("item_states")});
    refused.status = 500;
    fake.script(QStringLiteral("POST"), kPushPath, refused);

    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(!queueWrite(queue, 4).isEmpty());

    SyncPushChannel push(fake, [] { return QStringLiteral("tok"); });
    push.setBaseUrl(kHost);
    push.setQueue(&queue);
    push.flush();

    QTRY_VERIFY(!push.lastError().isEmpty());
    QCOMPARE(queue.pending().size(), 1);
    QCOMPARE(queue.pending().at(0).state, WriteState::Queued);
}

void TstSyncPushChannel::aSecondFlushWhileTheFirstIsInFlightSendsNothingTwice()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    fake.script(QStringLiteral("POST"), kPushPath,
                answer(m_synced, QStringLiteral("sequential"),
                       QStringList{QStringLiteral("item_states")}));
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(!queueWrite(queue, 4).isEmpty());

    SyncPushChannel push(fake, [] { return QStringLiteral("tok"); });
    push.setBaseUrl(kHost);
    push.setQueue(&queue);

    // A screen may ask twice - a tap and a refresh land together. The envelope
    // is one row's one envelope, and sending it twice would ask the server to
    // decide the same merge against a rev it has already bumped.
    push.flush();
    push.flush();
    QCOMPARE(fake.count(QStringLiteral("POST"), kPushPath), 1);

    fake.deliverAll();
    QTRY_COMPARE(queue.pending().size(), 0);
}

// Review round 1. Two properties this class claims and nothing held it to.
//
// The collections come from the REGISTRY, never from a name written in this
// file: a transport that named one would be a second author of what may leave
// the device (I1), and the pack declares three. Hard-coding the one collection
// a screen writes left every case above green.
//
// And a flush drains all of them in one pass, so the LAST reply must not be
// allowed to speak for the whole flush. A send that never landed was reported
// to nobody the moment a sibling collection answered cleanly - the same
// "refusal reported to nobody" hole this class closed for the settle path, one
// level out, and `lastError()` is the only thing that says a flush did not
// finish.
void TstSyncPushChannel::aFailureOnOneCollectionSurvivesASiblingsCleanAnswer()
{
    FakeArtworkTransport fake;
    ArtworkReply offline;
    offline.status = 0;
    offline.error = QStringLiteral("host unreachable");
    fake.scriptOnce(QStringLiteral("POST"), kPushPath, offline);
    fake.script(QStringLiteral("POST"), kPushPath,
                answer(QStringLiteral("push_tokens"), QStringLiteral("sequential"),
                       QStringList{QStringLiteral("token")}, {}, QStringLiteral("t1")));

    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-a"));
    QVERIFY(!queueWrite(queue, 4).isEmpty());
    QVERIFY(!queueTokenWrite(queue).isEmpty());

    SyncPushChannel push(fake, [] { return QStringLiteral("tok"); });
    push.setBaseUrl(kHost);
    push.setQueue(&queue);
    push.flush();

    // One request per collection with something waiting, in the pack's own
    // declaration order, and none at all for the collection with nothing.
    QCOMPARE(fake.count(QStringLiteral("POST"), kPushPath), 2);
    QCOMPARE(QJsonDocument::fromJson(fake.calls().at(0).json)
                 .object()
                 .value(QStringLiteral("collection"))
                 .toString(),
             m_synced);
    QCOMPARE(QJsonDocument::fromJson(fake.calls().at(1).json)
                 .object()
                 .value(QStringLiteral("collection"))
                 .toString(),
             QStringLiteral("push_tokens"));

    // The token write settled; the packing write did not, and still says so.
    QTRY_COMPARE(queue.pending().size(), 1);
    QCOMPARE(queue.pending().at(0).state, WriteState::Queued);
    QVERIFY2(!push.lastError().isEmpty(),
             "a clean sibling answer buried the send that never landed");
}


void TstSyncPushChannel::pushPropagatesRegisteredDeviceId()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"), kPushPath,
                answer(m_synced, QStringLiteral("sequential"),
                       QStringList{QStringLiteral("item_states")}));
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-header-1"));
    QVERIFY(!queueWrite(queue, 4).isEmpty());

    SyncPushChannel push(fake, [] { return QStringLiteral("tok"); });
    push.setBaseUrl(kHost);
    push.setQueue(&queue);
    push.flush();

    QCOMPARE(fake.deviceId(), QStringLiteral("dev-header-1"));
    QTRY_COMPARE(queue.pending().size(), 0);
}

void TstSyncPushChannel::addSettledHookChainsMultipleCallbacksWithoutOverwriting()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"), kPushPath,
                answer(m_synced, QStringLiteral("sequential"),
                       QStringList{QStringLiteral("item_states")}));
    DeviceStore store(m_dir.path());
    WriteQueue queue(store.records(), m_registry, QStringLiteral("dev-hook"));
    QVERIFY(!queueWrite(queue, 4).isEmpty());

    QStringList fired;
    SyncPushChannel push(fake, [] { return QStringLiteral("tok"); });
    push.setBaseUrl(kHost);
    push.setQueue(&queue);
    push.setSettledHook([&fired](const QString &col) {
        fired.append(QStringLiteral("first:") + col);
    });
    push.addSettledHook([&fired](const QString &col) {
        fired.append(QStringLiteral("second:") + col);
    });

    push.flush();
    QTRY_COMPARE(queue.pending().size(), 0);
    QCOMPARE(fired, QStringList({QStringLiteral("first:packing_plans"),
                                 QStringLiteral("second:packing_plans")}));
}

void TstSyncPushChannel::pushTokenChannelRegistersAndRotatesFcmToken()
{
    FakeArtworkTransport fake;
    const QString expectedId = PushTokenChannel::recordIdForDevice(QStringLiteral("dev-fcm-1"));
    QCOMPARE(expectedId.size(), 15);

    fake.script(QStringLiteral("POST"), kPushPath,
                answer(QStringLiteral("push_tokens"), QStringLiteral("sequential"),
                       QStringList{QStringLiteral("token"), QStringLiteral("platform"),
                                   QStringLiteral("device")},
                       {}, expectedId));

    PushTokenChannel channel(fake, [] { return QStringLiteral("jwt-fcm"); });
    channel.setBaseUrl(kHost);
    channel.setDeviceId(QStringLiteral("dev-fcm-1"));
    channel.setScopeId(QStringLiteral("scp-fcm-1"));
    channel.setPlatform(QStringLiteral("android"));

    bool doneCalled = false;
    bool doneOk = false;
    channel.registerToken(QStringLiteral("fcm-token-v1"),
                          [&](bool ok, const QString &err) {
                              doneCalled = true;
                              doneOk = ok;
                              QVERIFY2(ok, qPrintable(err));
                          });
    QTRY_VERIFY(doneCalled);
    QVERIFY(doneOk);
    QCOMPARE(channel.lastRegisteredToken(), QStringLiteral("fcm-token-v1"));
    QCOMPARE(fake.deviceId(), QStringLiteral("dev-fcm-1"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kPushPath), 1);

    const QJsonObject firstEnvelope = QJsonDocument::fromJson(fake.calls().at(0).json)
                                          .object()
                                          .value(QStringLiteral("rows"))
                                          .toArray()
                                          .at(0)
                                          .toObject();
    QCOMPARE(firstEnvelope.value(QStringLiteral("uuid")).toString(), expectedId);
    QCOMPARE(firstEnvelope.value(QStringLiteral("base_rev")).toInt(), 0);
    QCOMPARE(firstEnvelope.value(QStringLiteral("scope")).toString(), QStringLiteral("scp-fcm-1"));

    // Re-registering the identical token is an idempotent no-op.
    bool noopDone = false;
    channel.registerToken(QStringLiteral("fcm-token-v1"),
                          [&](bool ok, const QString &) { noopDone = ok; });
    QVERIFY(noopDone);
    QCOMPARE(fake.count(QStringLiteral("POST"), kPushPath), 1);

    // Rotating to a new FCM token posts base_rev = 1 with the previous token as base.
    bool rotated = false;
    channel.registerToken(QStringLiteral("fcm-token-v2"),
                          [&](bool ok, const QString &) { rotated = ok; });
    QTRY_VERIFY(rotated);
    QCOMPARE(fake.count(QStringLiteral("POST"), kPushPath), 2);
    const QJsonObject secondEnvelope = QJsonDocument::fromJson(fake.calls().at(1).json)
                                           .object()
                                           .value(QStringLiteral("rows"))
                                           .toArray()
                                           .at(0)
                                           .toObject();
    QCOMPARE(secondEnvelope.value(QStringLiteral("base_rev")).toInt(), 1);
}

QTEST_MAIN(TstSyncPushChannel)
#include "tst_sync_push_channel.moc"
