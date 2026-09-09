// Brief 17 / TDD 01 step 3.6 remainder: SyncPullChannel (cross-device pull).
//
// Cross-device Pack on local PB with 020: A taps -> push sequential ->
// B's last-good and packingItemStates() show the map; B was not the writer.

#include "AssetChannel.h"
#include "DayTripRepository.h"
#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "PackingDescriptor.h"
#include "SyncPullChannel.h"
#include "SyncPushChannel.h"
#include "TpNoModalDialogs.h"
#include "TpSyncPack.h"
#include "fake/FakeArtworkTransport.h"
#include "store/DeviceStore.h"
#include "sync/SyncedCollections.h"
#include "sync/WriteQueue.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

namespace {

const QString kHost = QStringLiteral("http://tp.test");
const QString kEmail = QStringLiteral("kelby@example.com");
const QString kTrip = QStringLiteral("trip1");

ArtworkReply jsonReply(int status, const QJsonObject &body)
{
    ArtworkReply reply;
    reply.status = status;
    reply.body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    return reply;
}

QJsonObject authBody()
{
    QJsonObject rec;
    rec.insert(QStringLiteral("id"), QStringLiteral("u1"));
    QJsonObject body;
    body.insert(QStringLiteral("token"), QStringLiteral("tok"));
    body.insert(QStringLiteral("record"), rec);
    return body;
}

QJsonObject wardrobeScopes()
{
    QJsonObject scope;
    QJsonArray modules;
    modules.append(QStringLiteral("wardrobe"));
    scope.insert(QStringLiteral("enabled_modules"), modules);
    QJsonArray one;
    one.append(QStringLiteral("u1"));
    scope.insert(QStringLiteral("members"), one);
    scope.insert(QStringLiteral("editors"), one);
    QJsonArray items;
    items.append(scope);
    QJsonObject body;
    body.insert(QStringLiteral("items"), items);
    return body;
}

QJsonObject planBodyWithStates(const QString &state, int rev = 3)
{
    QJsonObject line;
    line.insert(QStringLiteral("item_id"), QStringLiteral("i1"));
    line.insert(QStringLiteral("name"), QStringLiteral("Navy blazer"));
    line.insert(QStringLiteral("decision"), QStringLiteral("include"));
    QJsonArray lines;
    lines.append(line);

    QJsonObject user;
    user.insert(QStringLiteral("id"), QStringLiteral("u1"));
    QJsonObject traveler;
    traveler.insert(QStringLiteral("id"), QStringLiteral("t1"));
    traveler.insert(QStringLiteral("user"), user);

    QJsonObject states;
    states.insert(QStringLiteral("i1"), state);

    QJsonObject plan;
    plan.insert(QStringLiteral("id"), QStringLiteral("p1"));
    plan.insert(QStringLiteral("status"), QStringLiteral("active"));
    plan.insert(QStringLiteral("rev"), rev);
    plan.insert(QStringLiteral("traveler"), traveler);
    plan.insert(QStringLiteral("lines"), lines);
    plan.insert(QStringLiteral("item_states"), states);

    QJsonArray items;
    items.append(plan);
    QJsonObject body;
    body.insert(QStringLiteral("items"), items);
    return body;
}

QJsonObject planBodyWithoutRev(const QString &state)
{
    QJsonObject body = planBodyWithStates(state, 0);
    QJsonArray items = body.value(QStringLiteral("items")).toArray();
    QJsonObject plan = items.at(0).toObject();
    plan.remove(QStringLiteral("rev"));
    items.replace(0, plan);
    body.insert(QStringLiteral("items"), items);
    return body;
}

QJsonObject planBodyWithoutStates(const QString &state)
{
    QJsonObject body = planBodyWithStates(state, 3);
    QJsonArray items = body.value(QStringLiteral("items")).toArray();
    QJsonObject plan = items.at(0).toObject();
    plan.remove(QStringLiteral("item_states"));
    items.replace(0, plan);
    body.insert(QStringLiteral("items"), items);
    return body;
}

void scriptServer(FakeArtworkTransport &fake, const QJsonObject &plansBody, int plansStatus = 200)
{
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                jsonReply(200, authBody()));
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/scopes/records"),
                jsonReply(200, wardrobeScopes()));
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/packing_plans/records"),
                jsonReply(plansStatus, plansBody));
}

void configurePacking(AssetChannel &channel, const QString &root)
{
    channel.setBaseUrl(kHost);
    channel.setEmail(kEmail);
    channel.setPassword(QStringLiteral("secret"));
    channel.setTripId(kTrip);
    channel.setCacheRoot(root);
}

QString lastGoodPath(const QString &root)
{
    const QString safe = kPackingDescriptor.pack.sanitizeEmail(kEmail);
    return QDir(root).filePath(QStringLiteral("last-good-") + safe + QStringLiteral(".json"));
}

QJsonObject lastGoodDoc(const QString &root)
{
    QFile file(lastGoodPath(root));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

} // namespace

class TstSyncPullChannel : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void withNoTokenOrNoUrlNothingIsSent();
    void twoHundredWithItemStatesAndRevLandsInLastGood();
    void nonTwoHundredDoesNotLandInLastGood();
    void missingRevDoesNotLandInLastGood();
    void missingItemStatesDoesNotLandInLastGood();
    void channelSetterAndCustomBearer();
    void deviceBSeesDeviceASequentialMap();
    void inFlightSkip();

private:
    FixtureTrip *m_trip{nullptr};
};

void TstSyncPullChannel::initTestCase()
{
    m_trip = new FixtureTrip(this);
}

void TstSyncPullChannel::cleanupTestCase()
{
    delete m_trip;
    m_trip = nullptr;
}

void TstSyncPullChannel::withNoTokenOrNoUrlNothingIsSent()
{
    QTemporaryDir dir;
    FakeArtworkTransport fake;
    scriptServer(fake, planBodyWithStates(QStringLiteral("owned"), 3));

    AssetChannel noUrl(fake, kPackingDescriptor);
    noUrl.setCacheRoot(dir.path());
    SyncPullChannel pullNoUrl(&noUrl);
    pullNoUrl.pull();
    QCOMPARE(fake.calls().size(), 0);
    QVERIFY(!pullNoUrl.lastError().isEmpty());

    AssetChannel noToken(fake, kPackingDescriptor);
    noToken.setBaseUrl(kHost);
    noToken.setCacheRoot(dir.path());
    SyncPullChannel pullNoToken(&noToken);
    pullNoToken.pull();
    QCOMPARE(fake.calls().size(), 0);
    QVERIFY(!pullNoToken.lastError().isEmpty());
}

void TstSyncPullChannel::twoHundredWithItemStatesAndRevLandsInLastGood()
{
    QTemporaryDir dir;
    FakeArtworkTransport fake;
    scriptServer(fake, planBodyWithStates(QStringLiteral("owned"), 3));

    AssetChannel packing(fake, kPackingDescriptor);
    configurePacking(packing, dir.path());
    SyncPullChannel pull(&packing);

    pull.pull();

    QTRY_COMPARE(packing.packState(), QStringLiteral("ready"));
    QVERIFY(QFile::exists(lastGoodPath(dir.path())));
    const QJsonObject doc = lastGoodDoc(dir.path());
    const QJsonArray plans = doc.value(QStringLiteral("plans")).toArray();
    QCOMPARE(plans.size(), 1);
    const QJsonObject plan = plans.at(0).toObject();
    QCOMPARE(plan.value(QStringLiteral("rev")).toInt(), 3);
    const QJsonObject states = plan.value(QStringLiteral("item_states")).toObject();
    QCOMPARE(states.value(QStringLiteral("i1")).toString(), QStringLiteral("owned"));
}

void TstSyncPullChannel::nonTwoHundredDoesNotLandInLastGood()
{
    QTemporaryDir dir;
    FakeArtworkTransport fake;
    QJsonObject err;
    err.insert(QStringLiteral("message"), QStringLiteral("Internal Server Error"));
    scriptServer(fake, err, 500);

    AssetChannel packing(fake, kPackingDescriptor);
    configurePacking(packing, dir.path());
    SyncPullChannel pull(&packing);

    pull.pull();

    QTRY_COMPARE(packing.packState(), QStringLiteral("failed"));
    QVERIFY(!QFile::exists(lastGoodPath(dir.path())));
}

void TstSyncPullChannel::missingRevDoesNotLandInLastGood()
{
    QTemporaryDir dir;
    FakeArtworkTransport fake;
    scriptServer(fake, planBodyWithoutRev(QStringLiteral("owned")));

    AssetChannel packing(fake, kPackingDescriptor);
    configurePacking(packing, dir.path());
    SyncPullChannel pull(&packing);

    pull.pull();

    QTRY_COMPARE(packing.packState(), QStringLiteral("ready"));
    // Even though server answered 200, missing rev must NOT land in last-good!
    QVERIFY(!QFile::exists(lastGoodPath(dir.path())));
}

void TstSyncPullChannel::missingItemStatesDoesNotLandInLastGood()
{
    QTemporaryDir dir;
    FakeArtworkTransport fake;
    scriptServer(fake, planBodyWithoutStates(QStringLiteral("owned")));

    AssetChannel packing(fake, kPackingDescriptor);
    configurePacking(packing, dir.path());
    SyncPullChannel pull(&packing);

    pull.pull();

    QTRY_COMPARE(packing.packState(), QStringLiteral("ready"));
    // Missing item_states must NOT land in last-good!
    QVERIFY(!QFile::exists(lastGoodPath(dir.path())));
}

void TstSyncPullChannel::channelSetterAndCustomBearer()
{
    QTemporaryDir dir;
    FakeArtworkTransport fake;
    scriptServer(fake, planBodyWithStates(QStringLiteral("owned"), 3));

    SyncPullChannel pull(fake, [] { return QStringLiteral("tok"); }, nullptr);
    pull.pull();
    QCOMPARE(pull.lastError(), QStringLiteral("no channel configured"));

    AssetChannel packing(fake, kPackingDescriptor);
    configurePacking(packing, dir.path());
    packing.setBaseUrl(QString()); // clear baseUrl on channel to test setBaseUrl on pull
    pull.setChannel(&packing);
    pull.setBaseUrl(kHost);

    pull.pull();
    QTRY_COMPARE(packing.packState(), QStringLiteral("ready"));
    QVERIFY(QFile::exists(lastGoodPath(dir.path())));
}

void TstSyncPullChannel::deviceBSeesDeviceASequentialMap()
{
    QTemporaryDir dirA;
    QTemporaryDir dirB;
    FakeArtworkTransport fake;
    scriptServer(fake, planBodyWithStates(QStringLiteral("owned"), 3));

    // Device A sets up packing and write queue
    AssetChannel packingA(fake, kPackingDescriptor);
    configurePacking(packingA, dirA.path());
    const kvp::sync::CollectionRegistry registry =
        SyncedCollections::fromPack(TpSyncPack::shippedSyncPack());
    DeviceStore storeA(dirA.filePath(QStringLiteral("queue")));
    WriteQueue queueA(storeA.records(), registry, QStringLiteral("dev-a"));

    // Server push accepts
    QJsonObject result;
    result.insert(QStringLiteral("uuid"), QStringLiteral("p1"));
    result.insert(QStringLiteral("outcome"), QStringLiteral("sequential"));
    QJsonArray applied;
    applied.append(QStringLiteral("item_states"));
    result.insert(QStringLiteral("applied"), applied);
    QJsonArray results;
    results.append(result);
    QJsonObject pushBody;
    pushBody.insert(QStringLiteral("collection"), QStringLiteral("packing_plans"));
    pushBody.insert(QStringLiteral("results"), results);
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/tp/sync/push"),
                jsonReply(200, pushBody));

    FixtureRepository fixture(m_trip);
    DayTripRepository repoA(&fixture, nullptr, nullptr, nullptr, &packingA);
    repoA.setWriteQueue(&queueA);
    SyncPushChannel pushA(fake, [&packingA] { return packingA.token(); });
    pushA.setBaseUrl(kHost);
    pushA.setQueue(&queueA);
    repoA.setWritePush(&pushA);

    repoA.refreshPack();
    QTRY_COMPARE(repoA.packState(), QStringLiteral("ready"));

    // Device A packs i1
    repoA.setPacked(QStringLiteral("i1"), true);
    QTRY_VERIFY(repoA.pending().isEmpty());

    // Server now holds sequential packed map with bumped rev 4
    scriptServer(fake, planBodyWithStates(QStringLiteral("packed"), 4));

    // Device B sets up packing and pull channel
    AssetChannel packingB(fake, kPackingDescriptor);
    configurePacking(packingB, dirB.path());
    DayTripRepository repoB(&fixture, nullptr, nullptr, nullptr, &packingB);
    SyncPullChannel pullB(&packingB);
    repoB.setWritePull(&pullB);

    repoB.refreshPack();
    QTRY_COMPARE(repoB.packState(), QStringLiteral("ready"));

    // Device B (who was NOT the writer) now sees A's sequential map!
    QCOMPARE(repoB.packingItemStates().value(QStringLiteral("i1")).toString(),
             QStringLiteral("packed"));
    QVERIFY(QFile::exists(lastGoodPath(dirB.path())));
    const QJsonObject docB = lastGoodDoc(dirB.path());
    const QJsonArray plansB = docB.value(QStringLiteral("plans")).toArray();
    QCOMPARE(plansB.at(0).toObject().value(QStringLiteral("rev")).toInt(), 4);
}

void TstSyncPullChannel::inFlightSkip()
{
    QTemporaryDir dir;
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptServer(fake, planBodyWithStates(QStringLiteral("owned"), 3));

    AssetChannel packing(fake, kPackingDescriptor);
    configurePacking(packing, dir.path());
    SyncPullChannel pull(&packing);

    pull.pull();
    QVERIFY(pull.inFlight());

    // Second pull while first is in flight
    pull.pull();

    // Verify it didn't start duplicate requests
    QCOMPARE(fake.calls().size(), 1);
}

QTEST_MAIN(TstSyncPullChannel)
#include "tst_sync_pull_channel.moc"
