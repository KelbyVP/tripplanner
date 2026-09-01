// Brief 17: packing descriptor on AssetChannel. Fake transport. No Network.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QStringList>
#include <QTemporaryDir>
#include <QUrl>
#include <QUrlQuery>

#include "AssetChannel.h"
#include "JsonFileStore.h"
#include "PackingDescriptor.h"
#include "fake/FakeArtworkTransport.h"

class TstPackingChannel : public QObject
{
    Q_OBJECT

private slots:
    void theDescriptorIsAValueAndTheOthersCarryNoPackOps();
    void emptyEmailStaysIdleAndMakesNoCall();
    void artworkClientStaysIdleAndMakesNoCall();
    void kelbyListsVisiblePlansWithoutAScopeFilter();
    void lastGoodPaintsBeforeTheReply();
    void artworkClientDoesNotReadLastGood();
    void setPackedPatchesStateOnly();
    void canEditFalseMakesNoPatch();
    void wornTapMakesNoPatch();
    void packingPlansPatchNeverHappens();
    void pendingFileHoldsOnlyItemIdAndState();
    void descriptorOpsCoverTheWardrobeAndCacheEdges();
    void archivedIsDroppedAndActiveBeatsDraft();
    void lastGoodSurvivesAuthStatusZero();
    void emptyPlanListIsHonestEmptyAndClearsLastGood();
    void nonWardrobeMemberMakesNoPlansCall();
    void writeRefusedSurfacesAMessage();
    void fiveXxRetriesFromPendingOnRefresh();
    void toBuyAndForeignIdMakeNoPatch();
    void uncheckPatchesOwned();
    void setTravelerIdReloadsTheSelectedPlan();
    void patch404RevertsWithoutAMessage();
    void errorRepliesFinishThePack();
    void emptyIncludeIdsSkipTheItemsGet();
    void alreadyPackedAndEmptyIdAreNoOps();
    void artworkDescriptorEnsurePackIsANoOp();
    void inFlightEnsureDoesNotDoubleStart();
    void expandUserPicksTheMatchingTraveler();
    void unmatchedUserFallsBackToFirstPlan();
    void packLastErrorNamesAFailedLogin();
    void emptyLinesAndGapsAreEmpty();
    void retryPendingRefusesAndDrops();
    void travelerStringAndEmptyItemIds();
    void twoPendingDropsOneAndKeepsTheOther();
    void missingStateRevertsByRemoval();
    void scopesArrayBodyStaysIdle();
    void travelerBoolAndBareUserObject();
    void artworkSetTravelerWritesNothing();
    void retryPendingSkipsBlanksAndRevertsOnZero();
    void setPackedStatusZeroReverts();
    void unmatchedTravelerStillIncludesFirstPlan();
    void emptyDecisionLineIsIncluded();
};

namespace {

const QString kHost = QStringLiteral("http://packing.test");
const QString kTrip = QStringLiteral("trip1");
const QString kEmail = QStringLiteral("kelby@example.com");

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

QJsonObject wardrobeScopes(bool editor)
{
    QJsonObject scope;
    QJsonArray modules;
    modules.append(QStringLiteral("wardrobe"));
    scope.insert(QStringLiteral("enabled_modules"), modules);
    QJsonArray members;
    members.append(QStringLiteral("u1"));
    scope.insert(QStringLiteral("members"), members);
    QJsonArray editors;
    if (editor)
        editors.append(QStringLiteral("u1"));
    scope.insert(QStringLiteral("editors"), editors);
    QJsonObject body;
    QJsonArray items;
    items.append(scope);
    body.insert(QStringLiteral("items"), items);
    return body;
}

QJsonObject onePlan()
{
    QJsonObject line;
    line.insert(QStringLiteral("item_id"), QStringLiteral("i1"));
    line.insert(QStringLiteral("name"), QStringLiteral("Navy blazer"));
    line.insert(QStringLiteral("decision"), QStringLiteral("include"));
    line.insert(QStringLiteral("reason"), QStringLiteral("Evenings."));
    QJsonArray covers;
    covers.append(QStringLiteral("o1"));
    line.insert(QStringLiteral("covers_occasion_ids"), covers);
    QJsonObject traveler;
    traveler.insert(QStringLiteral("id"), QStringLiteral("t1"));
    QJsonObject user;
    user.insert(QStringLiteral("id"), QStringLiteral("u1"));
    user.insert(QStringLiteral("display_name"), QStringLiteral("Kelby"));
    traveler.insert(QStringLiteral("user"), user);
    QJsonObject plan;
    plan.insert(QStringLiteral("id"), QStringLiteral("p1"));
    plan.insert(QStringLiteral("status"), QStringLiteral("active"));
    plan.insert(QStringLiteral("traveler"), traveler);
    QJsonArray lines;
    lines.append(line);
    plan.insert(QStringLiteral("lines"), lines);
    plan.insert(QStringLiteral("leave_out"), QJsonArray());
    plan.insert(QStringLiteral("gaps"), QJsonArray());
    QJsonObject body;
    QJsonArray items;
    items.append(plan);
    body.insert(QStringLiteral("items"), items);
    return body;
}

QJsonObject itemsBody(const QString &state)
{
    QJsonObject item;
    item.insert(QStringLiteral("id"), QStringLiteral("i1"));
    item.insert(QStringLiteral("state"), state);
    QJsonObject body;
    QJsonArray items;
    items.append(item);
    body.insert(QStringLiteral("items"), items);
    return body;
}

void scriptHappyPath(FakeArtworkTransport *fake, bool editor = true)
{
    fake->script(QStringLiteral("POST"),
                 QStringLiteral("/api/collections/users/auth-with-password"),
                 jsonReply(200, authBody()));
    fake->script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                 jsonReply(200, wardrobeScopes(editor)));
    fake->script(QStringLiteral("GET"),
                 QStringLiteral("/api/collections/packing_plans/records"),
                 jsonReply(200, onePlan()));
    fake->script(QStringLiteral("GET"), QStringLiteral("/api/collections/items/records"),
                 jsonReply(200, itemsBody(QStringLiteral("owned"))));
}

void point(AssetChannel *channel, const QTemporaryDir &dir)
{
    channel->setBaseUrl(kHost);
    channel->setEmail(kEmail);
    channel->setPassword(QStringLiteral("secret"));
    channel->setTripId(kTrip);
    channel->setCacheRoot(dir.path());
}

QString lastGoodPath(const QTemporaryDir &dir)
{
    const QString safe = kPackingDescriptor.pack.sanitizeEmail(kEmail);
    return QDir(dir.path()).filePath(QStringLiteral("last-good-") + safe
                                     + QStringLiteral(".json"));
}

QJsonObject lastGoodDoc(const QTemporaryDir &dir)
{
    QFile file(lastGoodPath(dir));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

} // namespace

void TstPackingChannel::theDescriptorIsAValueAndTheOthersCarryNoPackOps()
{
    QCOMPARE(QString(kPackingDescriptor.name), QStringLiteral("packing"));
    QCOMPARE(QString(kPackingDescriptor.collection), QStringLiteral("packing_plans"));
    QVERIFY(kPackingDescriptor.pack.plansUrl != nullptr);
    QVERIFY(kPackingDescriptor.pack.emailAllowed != nullptr);
    QVERIFY(!kArtworkDescriptor.pack.plansUrl);
    QVERIFY(!kCaptionDescriptor.pack.plansUrl);
}

void TstPackingChannel::emptyEmailStaysIdleAndMakesNoCall()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setTripId(kTrip);
    channel.setCacheRoot(dir.path());
    channel.ensurePack();
    QCOMPARE(channel.packState(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstPackingChannel::artworkClientStaysIdleAndMakesNoCall()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setTripId(kTrip);
    channel.setCacheRoot(dir.path());
    channel.ensurePack();
    QCOMPARE(channel.packState(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
    QVERIFY(!channel.setPacked(QStringLiteral("i1"), true));
}

void TstPackingChannel::kelbyListsVisiblePlansWithoutAScopeFilter()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    QSignalSpy spy(channel.channelSignals(), &AssetChannelSignals::changed);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QCOMPARE(channel.packPlans().size(), 1);
    QVERIFY(channel.packCanEdit());
    QVERIFY(channel.packCanRead());
    bool sawScope = false;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.url.path() == QLatin1String("/api/collections/packing_plans/records")) {
            const QUrlQuery query(call.url);
            QVERIFY(!query.queryItemValue(QStringLiteral("filter")).contains(
                QStringLiteral("scope")));
            sawScope = true;
        }
        QVERIFY(call.url.path() != QLatin1String("/api/collections/packing_plans/records")
                || call.method != QLatin1String("PATCH"));
    }
    QVERIFY(sawScope);
    Q_UNUSED(spy);
}

void TstPackingChannel::lastGoodPaintsBeforeTheReply()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    QTemporaryDir dir;
    AssetChannel first(fake, kPackingDescriptor);
    point(&first, dir);
    first.ensurePack();
    QTRY_COMPARE(first.packState(), QStringLiteral("ready"));

    FakeArtworkTransport secondFake;
    secondFake.setAutoDeliver(false);
    scriptHappyPath(&secondFake);
    AssetChannel second(secondFake, kPackingDescriptor);
    point(&second, dir);
    second.ensurePack();
    QCOMPARE(second.packPlans().size(), 1);
    QCOMPARE(second.packState(), QStringLiteral("ready"));
    QVERIFY(secondFake.calls().size() > 0);
    QCOMPARE(secondFake.count(QStringLiteral("GET"),
                              QStringLiteral("/api/collections/packing_plans/records")),
             0);
}

void TstPackingChannel::artworkClientDoesNotReadLastGood()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    QTemporaryDir dir;
    AssetChannel first(fake, kPackingDescriptor);
    point(&first, dir);
    first.ensurePack();
    QTRY_COMPARE(first.packState(), QStringLiteral("ready"));

    FakeArtworkTransport idleFake;
    AssetChannel idle(idleFake, kPackingDescriptor);
    idle.setBaseUrl(kHost);
    idle.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    idle.setPassword(QStringLiteral("secret"));
    idle.setTripId(kTrip);
    idle.setCacheRoot(dir.path());
    idle.ensurePack();
    QCOMPARE(idle.packPlans().size(), 0);
    QCOMPARE(idle.packState(), QStringLiteral("idle"));
}

void TstPackingChannel::setPackedPatchesStateOnly()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    ArtworkReply patched;
    patched.status = 200;
    patched.body = QByteArrayLiteral("{\"id\":\"i1\",\"state\":\"packed\"}");
    fake.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"), patched);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QVERIFY(channel.setPacked(QStringLiteral("i1"), true));
    QTRY_VERIFY(fake.count(QStringLiteral("PATCH"),
                            QStringLiteral("/api/collections/items/records/i1"))
                >= 1);
    QTRY_COMPARE(lastGoodDoc(dir).value(QStringLiteral("pendingPatches")).toArray().size(),
                 0);
    QCOMPARE(QJsonDocument::fromJson(fake.calls().last().json).object().keys(),
             QStringList{QStringLiteral("state")});
}

void TstPackingChannel::canEditFalseMakesNoPatch()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake, false);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QVERIFY(!channel.packCanEdit());
    QVERIFY(!channel.setPacked(QStringLiteral("i1"), true));
    QCOMPARE(fake.count(QStringLiteral("PATCH"),
                         QStringLiteral("/api/collections/items/records/i1")),
             0);
}

void TstPackingChannel::wornTapMakesNoPatch()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/items/records"),
                jsonReply(200, itemsBody(QStringLiteral("worn"))));
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QVERIFY(!channel.setPacked(QStringLiteral("i1"), false));
    QCOMPARE(fake.count(QStringLiteral("PATCH"),
                         QStringLiteral("/api/collections/items/records/i1")),
             0);
}

void TstPackingChannel::packingPlansPatchNeverHappens()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    ArtworkReply patched;
    patched.status = 200;
    fake.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"), patched);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    channel.setPacked(QStringLiteral("i1"), true);
    QTRY_VERIFY(fake.calls().size() > 0);
    for (const ArtworkCall &call : fake.calls()) {
        QVERIFY(!(call.method == QLatin1String("PATCH")
                  && call.url.path().contains(QLatin1String("packing_plans"))));
    }
}

void TstPackingChannel::pendingFileHoldsOnlyItemIdAndState()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    fake.setAutoDeliver(false);
    ArtworkReply hang;
    hang.status = 500;
    fake.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"), hang);
    QVERIFY(channel.setPacked(QStringLiteral("i1"), true));
    const QJsonObject doc = lastGoodDoc(dir);
    const QJsonArray pending = doc.value(QStringLiteral("pendingPatches")).toArray();
    QCOMPARE(pending.size(), 1);
    const QJsonObject row = pending.at(0).toObject();
    QCOMPARE(row.size(), 2);
    QCOMPARE(row.value(QStringLiteral("itemId")).toString(), QStringLiteral("i1"));
    QCOMPARE(row.value(QStringLiteral("state")).toString(), QStringLiteral("packed"));
}

void TstPackingChannel::descriptorOpsCoverTheWardrobeAndCacheEdges()
{
    const AssetPackOps &pack = kPackingDescriptor.pack;
    QVERIFY(!pack.emailAllowed(QString()));
    QVERIFY(!pack.emailAllowed(QStringLiteral("  ")));
    QVERIFY(!pack.emailAllowed(QStringLiteral("artwork-client@tripplanner.local")));
    QVERIFY(pack.emailAllowed(QStringLiteral("kelby@example.com")));
    QCOMPARE(pack.sanitizeEmail(QStringLiteral("Kelby@Example.COM")),
             QStringLiteral("kelby_example_com"));

    QJsonObject memberObj;
    memberObj.insert(QStringLiteral("id"), QStringLiteral("u1"));
    QJsonArray members;
    members.append(memberObj);
    QJsonObject scope;
    scope.insert(QStringLiteral("enabled_modules"), QStringLiteral("wardrobe"));
    scope.insert(QStringLiteral("members"), members);
    QJsonArray editors;
    editors.append(QStringLiteral("u1"));
    scope.insert(QStringLiteral("editors"), editors);
    QJsonArray scopes;
    scopes.append(scope);
    QVERIFY(pack.isWardrobeMember(scopes, QStringLiteral("u1")));
    QVERIFY(pack.isWardrobeEditor(scopes, QStringLiteral("u1")));
    QVERIFY(!pack.isWardrobeMember(scopes, QString()));
    QVERIFY(!pack.isWardrobeEditor(scopes, QString()));
    QVERIFY(!pack.isWardrobeEditor(QJsonArray(), QStringLiteral("u1")));

    QJsonObject other;
    other.insert(QStringLiteral("enabled_modules"), QJsonArray());
    QJsonArray onlyOther;
    onlyOther.append(other);
    QVERIFY(!pack.isWardrobeMember(onlyOther, QStringLiteral("u1")));
    QVERIFY(!pack.isWardrobeEditor(onlyOther, QStringLiteral("u1")));
    scopes.append(other);
    QVERIFY(pack.isWardrobeMember(scopes, QStringLiteral("u1")));

    const QUrl itemsEmpty = pack.itemsUrl(QUrl(kHost), QStringList());
    QVERIFY(!QUrlQuery(itemsEmpty).hasQueryItem(QStringLiteral("filter")));
    const QUrl itemsOne = pack.itemsUrl(QUrl(kHost), QStringList{QStringLiteral("i1")});
    QVERIFY(QUrlQuery(itemsOne).queryItemValue(QStringLiteral("filter")).contains(
        QStringLiteral("i1")));
    QCOMPARE(pack.patchBody(QStringLiteral("packed")).value(QStringLiteral("state")).toString(),
             QStringLiteral("packed"));
    QVERIFY(pack.itemPatchUrl(QUrl(kHost), QStringLiteral("i1")).path().endsWith(
        QStringLiteral("/i1")));

    QTemporaryDir dir;
    QJsonObject doc;
    doc.insert(QStringLiteral("packingEmail"), kEmail);
    doc.insert(QStringLiteral("tripId"), kTrip);
    doc.insert(QStringLiteral("plans"), QJsonArray());
    QVERIFY(pack.cacheWrite(dir.path(), kEmail, doc));
    QVERIFY(!pack.cacheWrite(dir.path(), QStringLiteral("artwork-client@tripplanner.local"),
                             doc));
    QJsonObject read;
    QVERIFY(pack.cacheRead(dir.path(), kEmail, kTrip, &read));
    QVERIFY(!pack.cacheRead(dir.path(), kEmail, QStringLiteral("other-trip"), &read));
    QJsonObject mismatch = doc;
    mismatch.insert(QStringLiteral("packingEmail"), QStringLiteral("other@x.com"));
    QVERIFY(pack.cacheWrite(dir.path(), kEmail, mismatch));
    QVERIFY(!pack.cacheRead(dir.path(), kEmail, kTrip, &read));
    QVERIFY(!pack.cacheRead(dir.path(), kEmail, QStringLiteral("other"), &read));
    QVERIFY(!pack.cacheRead(dir.path(), QStringLiteral("other@x.com"), kTrip, &read));
    QVERIFY(!pack.cacheRead(dir.path(), kEmail, kTrip, nullptr));
    QVERIFY(!pack.cacheRead(QString(), kEmail, kTrip, &read));
    QVERIFY(!pack.cacheRead(dir.path(), QString(), kTrip, &read));
    QVERIFY(!pack.emailAllowed(QStringLiteral("artwork-client@tripplanner.local")));
    QVERIFY(!pack.cacheWrite(QString(), kEmail, doc));
    pack.cacheClearTrip(dir.path(), QStringLiteral("artwork-client@tripplanner.local"),
                        kTrip);
    pack.cacheClearTrip(dir.path(), kEmail, QString());
    pack.cacheClearTrip(QStringLiteral("/no/such/packing-cache"), kEmail, kTrip);

    const QUrl skipEmpty = pack.itemsUrl(QUrl(kHost),
                                         QStringList{QString(), QStringLiteral("i1")});
    QVERIFY(QUrlQuery(skipEmpty).queryItemValue(QStringLiteral("filter")).contains(
        QStringLiteral("i1")));

    QJsonArray stringMembers;
    stringMembers.append(QStringLiteral("u1"));
    QVERIFY(!pack.isWardrobeMember(QJsonArray(), QStringLiteral("u1")));
    QJsonObject notWardrobe;
    notWardrobe.insert(QStringLiteral("enabled_modules"), QJsonValue(1));
    notWardrobe.insert(QStringLiteral("members"), QStringLiteral("u1"));
    QJsonArray mixed;
    mixed.append(notWardrobe);
    QVERIFY(!pack.isWardrobeMember(mixed, QStringLiteral("u1")));
    QJsonObject arrayMods;
    QJsonArray mods;
    mods.append(QStringLiteral("deck"));
    arrayMods.insert(QStringLiteral("enabled_modules"), mods);
    arrayMods.insert(QStringLiteral("members"), stringMembers);
    mixed.append(arrayMods);
    QVERIFY(!pack.isWardrobeMember(mixed, QStringLiteral("u1")));
    mods.append(QStringLiteral("wardrobe"));
    arrayMods.insert(QStringLiteral("enabled_modules"), mods);
    mixed = QJsonArray();
    mixed.append(arrayMods);
    QVERIFY(pack.isWardrobeMember(mixed, QStringLiteral("u1")));
    QVERIFY(!pack.isWardrobeEditor(mixed, QStringLiteral("")));
    QJsonObject stringMembersScope;
    stringMembersScope.insert(QStringLiteral("enabled_modules"),
                              QStringLiteral("wardrobe"));
    stringMembersScope.insert(QStringLiteral("members"), QStringLiteral("u1"));
    stringMembersScope.insert(QStringLiteral("editors"), QStringLiteral("u1"));
    QJsonArray stringScopes;
    stringScopes.append(stringMembersScope);
    QVERIFY(pack.isWardrobeMember(stringScopes, QStringLiteral("u1")));
    QVERIFY(pack.isWardrobeEditor(stringScopes, QStringLiteral("u1")));
    QVERIFY(!pack.cacheRead(dir.path(),
                            QStringLiteral("artwork-client@tripplanner.local"), kTrip,
                            &read));
    QVERIFY(!pack.isWardrobeEditor(mixed, QStringLiteral("u1")));
    arrayMods.insert(QStringLiteral("editors"), stringMembers);
    mixed = QJsonArray();
    mixed.append(arrayMods);
    QVERIFY(pack.isWardrobeEditor(mixed, QStringLiteral("u1")));

    QJsonObject unknown;
    unknown.insert(QStringLiteral("status"), QStringLiteral("mystery"));
    unknown.insert(QStringLiteral("traveler"), QJsonValue());
    QJsonArray ranked;
    ranked.append(unknown);
    QCOMPARE(pack.visiblePlans(ranked).size(), 1);
    pack.cacheClearTrip(dir.path(), kEmail, QStringLiteral("other"));
    QVERIFY(QFile::exists(lastGoodPath(dir)));
    pack.cacheClearTrip(dir.path(), kEmail, kTrip);
    QVERIFY(!QFile::exists(lastGoodPath(dir)));
}

void TstPackingChannel::archivedIsDroppedAndActiveBeatsDraft()
{
    const AssetPackOps &pack = kPackingDescriptor.pack;
    QJsonArray items;
    QJsonObject archived;
    archived.insert(QStringLiteral("status"), QStringLiteral("archived"));
    archived.insert(QStringLiteral("traveler"), QStringLiteral("t1"));
    archived.insert(QStringLiteral("id"), QStringLiteral("old"));
    items.append(archived);
    QJsonObject draft;
    draft.insert(QStringLiteral("status"), QStringLiteral("draft"));
    draft.insert(QStringLiteral("traveler"), QStringLiteral("t1"));
    draft.insert(QStringLiteral("id"), QStringLiteral("d1"));
    items.append(draft);
    QJsonObject active;
    active.insert(QStringLiteral("status"), QStringLiteral("active"));
    active.insert(QStringLiteral("traveler"), QStringLiteral("t1"));
    active.insert(QStringLiteral("id"), QStringLiteral("a1"));
    items.append(active);
    QJsonObject packed;
    packed.insert(QStringLiteral("status"), QStringLiteral("packed"));
    packed.insert(QStringLiteral("traveler"), QStringLiteral("t2"));
    packed.insert(QStringLiteral("id"), QStringLiteral("p2"));
    items.append(packed);
    const QJsonArray visible = pack.visiblePlans(items);
    QCOMPARE(visible.size(), 2);
    QCOMPARE(visible.at(0).toObject().value(QStringLiteral("id")).toString(),
             QStringLiteral("a1"));
    QCOMPARE(visible.at(1).toObject().value(QStringLiteral("id")).toString(),
             QStringLiteral("p2"));
}

void TstPackingChannel::lastGoodSurvivesAuthStatusZero()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    QTemporaryDir dir;
    AssetChannel first(fake, kPackingDescriptor);
    point(&first, dir);
    first.ensurePack();
    QTRY_COMPARE(first.packState(), QStringLiteral("ready"));

    FakeArtworkTransport down;
    ArtworkReply offline;
    offline.status = 0;
    offline.error = QStringLiteral("timeout");
    down.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"), offline);
    AssetChannel second(down, kPackingDescriptor);
    point(&second, dir);
    second.ensurePack();
    QCOMPARE(second.packPlans().size(), 1);
    QTRY_COMPARE(second.packState(), QStringLiteral("offline"));
    QCOMPARE(second.packPlans().size(), 1);
}

void TstPackingChannel::emptyPlanListIsHonestEmptyAndClearsLastGood()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    QTemporaryDir dir;
    AssetChannel first(fake, kPackingDescriptor);
    point(&first, dir);
    first.ensurePack();
    QTRY_COMPARE(first.packState(), QStringLiteral("ready"));
    QVERIFY(QFile::exists(lastGoodPath(dir)));

    FakeArtworkTransport empty;
    empty.script(QStringLiteral("POST"),
                 QStringLiteral("/api/collections/users/auth-with-password"),
                 jsonReply(200, authBody()));
    empty.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                 jsonReply(200, wardrobeScopes(true)));
    QJsonObject none;
    none.insert(QStringLiteral("items"), QJsonArray());
    empty.script(QStringLiteral("GET"), QStringLiteral("/api/collections/packing_plans/records"),
                 jsonReply(200, none));
    AssetChannel second(empty, kPackingDescriptor);
    point(&second, dir);
    second.ensurePack();
    QTRY_COMPARE(second.packState(), QStringLiteral("empty"));
    QVERIFY(!QFile::exists(lastGoodPath(dir)));
    QVERIFY(!second.setPacked(QStringLiteral("i1"), true));
}

void TstPackingChannel::nonWardrobeMemberMakesNoPlansCall()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                jsonReply(200, authBody()));
    QJsonObject body;
    body.insert(QStringLiteral("items"), QJsonArray());
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                jsonReply(200, body));
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("idle"));
    QCOMPARE(fake.count(QStringLiteral("GET"),
                         QStringLiteral("/api/collections/packing_plans/records")),
             0);
}

void TstPackingChannel::writeRefusedSurfacesAMessage()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    ArtworkReply refused;
    refused.status = 403;
    fake.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"), refused);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QSignalSpy spy(channel.channelSignals(), &AssetChannelSignals::writeRefused);
    QVERIFY(channel.setPacked(QStringLiteral("i1"), true));
    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(channel.packWriteMessage(), QStringLiteral("The server refused that."));
    QCOMPARE(channel.packItemStates().value(QStringLiteral("i1")).toString(),
             QStringLiteral("owned"));
}

void TstPackingChannel::fiveXxRetriesFromPendingOnRefresh()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    ArtworkReply fail;
    fail.status = 500;
    fake.scriptOnce(QStringLiteral("PATCH"),
                    QStringLiteral("/api/collections/items/records/i1"), fail);
    ArtworkReply ok;
    ok.status = 200;
    ok.body = QByteArrayLiteral("{\"id\":\"i1\",\"state\":\"packed\"}");
    fake.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"), ok);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QVERIFY(channel.setPacked(QStringLiteral("i1"), true));
    QTRY_COMPARE(fake.count(QStringLiteral("PATCH"),
                             QStringLiteral("/api/collections/items/records/i1")),
                 1);
    QCOMPARE(lastGoodDoc(dir).value(QStringLiteral("pendingPatches")).toArray().size(), 1);
    channel.ensurePack();
    QTRY_COMPARE(fake.count(QStringLiteral("PATCH"),
                             QStringLiteral("/api/collections/items/records/i1")),
                 2);
    QTRY_COMPARE(lastGoodDoc(dir).value(QStringLiteral("pendingPatches")).toArray().size(), 0);
}

void TstPackingChannel::toBuyAndForeignIdMakeNoPatch()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/items/records"),
                jsonReply(200, itemsBody(QStringLiteral("to_buy"))));
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QVERIFY(!channel.setPacked(QStringLiteral("i1"), true));
    QVERIFY(!channel.setPacked(QStringLiteral("other"), true));
    QCOMPARE(fake.count(QStringLiteral("PATCH"),
                         QStringLiteral("/api/collections/items/records/i1")),
             0);
}

void TstPackingChannel::uncheckPatchesOwned()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/items/records"),
                jsonReply(200, itemsBody(QStringLiteral("packed"))));
    ArtworkReply patched;
    patched.status = 200;
    patched.body = QByteArrayLiteral("{\"id\":\"i1\",\"state\":\"owned\"}");
    fake.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"), patched);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QVERIFY(channel.setPacked(QStringLiteral("i1"), false));
    QTRY_VERIFY(fake.count(QStringLiteral("PATCH"),
                            QStringLiteral("/api/collections/items/records/i1"))
                >= 1);
    QCOMPARE(QJsonDocument::fromJson(fake.calls().last().json).object()
                 .value(QStringLiteral("state"))
                 .toString(),
             QStringLiteral("owned"));
}

void TstPackingChannel::setTravelerIdReloadsTheSelectedPlan()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    const QString first = channel.packTravelerId();
    QVERIFY(!first.isEmpty());
    channel.setPackTravelerId(first);
    QCOMPARE(channel.packTravelerId(), first);
    channel.setPackTravelerId(QStringLiteral("t-other"));
    QCOMPARE(channel.packTravelerId(), QStringLiteral("t-other"));
}

void TstPackingChannel::patch404RevertsWithoutAMessage()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    ArtworkReply gone;
    gone.status = 404;
    fake.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"), gone);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QVERIFY(channel.setPacked(QStringLiteral("i1"), true));
    QTRY_COMPARE(channel.packItemStates().value(QStringLiteral("i1")).toString(),
                 QStringLiteral("owned"));
    QVERIFY(channel.packWriteMessage().isEmpty());
}

void TstPackingChannel::errorRepliesFinishThePack()
{
    struct Case {
        int scopes;
        int plans;
        int items;
        const char *state;
    };
    const Case cases[] = {
        {0, 200, 200, "offline"},
        {401, 200, 200, "failed"},
        {500, 200, 200, "failed"},
        {200, 0, 200, "offline"},
        {200, 401, 200, "failed"},
        {200, 404, 200, "empty"},
        {200, 500, 200, "failed"},
        {200, 200, 0, "offline"},
        {200, 200, 401, "failed"},
        {200, 200, 500, "failed"},
    };
    for (const Case &row : cases) {
        FakeArtworkTransport fake;
        fake.script(QStringLiteral("POST"),
                    QStringLiteral("/api/collections/users/auth-with-password"),
                    jsonReply(200, authBody()));
        fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                    jsonReply(row.scopes, wardrobeScopes(true)));
        fake.script(QStringLiteral("GET"),
                    QStringLiteral("/api/collections/packing_plans/records"),
                    jsonReply(row.plans, onePlan()));
        fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/items/records"),
                    jsonReply(row.items, itemsBody(QStringLiteral("owned"))));
        AssetChannel channel(fake, kPackingDescriptor);
        QTemporaryDir dir;
        point(&channel, dir);
        channel.ensurePack();
        QTRY_COMPARE(channel.packState(), QString::fromLatin1(row.state));
    }
}

void TstPackingChannel::emptyIncludeIdsSkipTheItemsGet()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                jsonReply(200, authBody()));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                jsonReply(200, wardrobeScopes(true)));
    QJsonObject plan = onePlan().value(QStringLiteral("items")).toArray().at(0).toObject();
    QJsonObject skip;
    skip.insert(QStringLiteral("name"), QStringLiteral("Skip"));
    skip.insert(QStringLiteral("decision"), QStringLiteral("leave"));
    QJsonArray lines;
    lines.append(skip);
    plan.insert(QStringLiteral("lines"), lines);
    QJsonObject gap;
    gap.insert(QStringLiteral("reason"), QStringLiteral("Need a shell."));
    QJsonArray gaps;
    gaps.append(gap);
    plan.insert(QStringLiteral("gaps"), gaps);
    QJsonObject body;
    QJsonArray items;
    items.append(plan);
    body.insert(QStringLiteral("items"), items);
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/packing_plans/records"),
                jsonReply(200, body));
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("GET"),
                         QStringLiteral("/api/collections/items/records")),
             0);
}

void TstPackingChannel::alreadyPackedAndEmptyIdAreNoOps()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/items/records"),
                jsonReply(200, itemsBody(QStringLiteral("packed"))));
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QVERIFY(!channel.setPacked(QString(), true));
    QVERIFY(!channel.setPacked(QStringLiteral("i1"), true));
    QCOMPARE(fake.count(QStringLiteral("PATCH"),
                         QStringLiteral("/api/collections/items/records/i1")),
             0);
}

void TstPackingChannel::artworkDescriptorEnsurePackIsANoOp()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    AssetChannel channel(fake, kArtworkDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QCOMPARE(fake.calls().size(), 0);
    QCOMPARE(channel.packState(), QStringLiteral("idle"));
}

void TstPackingChannel::inFlightEnsureDoesNotDoubleStart()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHappyPath(&fake);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    const int first = fake.calls().size();
    channel.ensurePack();
    QCOMPARE(fake.calls().size(), first);
}

void TstPackingChannel::expandUserPicksTheMatchingTraveler()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                jsonReply(200, authBody()));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                jsonReply(200, wardrobeScopes(true)));
    QJsonObject other = onePlan().value(QStringLiteral("items")).toArray().at(0).toObject();
    other.insert(QStringLiteral("id"), QStringLiteral("p0"));
    QJsonObject otherTraveler;
    otherTraveler.insert(QStringLiteral("id"), QStringLiteral("t0"));
    otherTraveler.insert(QStringLiteral("user"), QStringLiteral("u0"));
    other.insert(QStringLiteral("traveler"), otherTraveler);
    QJsonObject mine = onePlan().value(QStringLiteral("items")).toArray().at(0).toObject();
    QJsonObject expandUser;
    expandUser.insert(QStringLiteral("id"), QStringLiteral("u1"));
    QJsonObject expand;
    expand.insert(QStringLiteral("user"), expandUser);
    QJsonObject traveler;
    traveler.insert(QStringLiteral("id"), QStringLiteral("t-me"));
    traveler.insert(QStringLiteral("expand"), expand);
    mine.insert(QStringLiteral("traveler"), traveler);
    mine.insert(QStringLiteral("id"), QStringLiteral("p-me"));
    QJsonObject body;
    QJsonArray items;
    items.append(other);
    items.append(mine);
    body.insert(QStringLiteral("items"), items);
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/packing_plans/records"),
                jsonReply(200, body));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/items/records"),
                jsonReply(200, itemsBody(QStringLiteral("owned"))));
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QCOMPARE(channel.packTravelerId(), QStringLiteral("t-me"));
    QVERIFY(channel.packLastError().isEmpty());
}

void TstPackingChannel::unmatchedUserFallsBackToFirstPlan()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                jsonReply(200, authBody()));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                jsonReply(200, wardrobeScopes(true)));
    QJsonObject first = onePlan().value(QStringLiteral("items")).toArray().at(0).toObject();
    QJsonObject traveler;
    traveler.insert(QStringLiteral("id"), QStringLiteral("t-first"));
    traveler.insert(QStringLiteral("user"), QStringLiteral("u9"));
    first.insert(QStringLiteral("traveler"), traveler);
    first.insert(QStringLiteral("id"), QStringLiteral("p-first"));
    QJsonObject body;
    QJsonArray items;
    items.append(first);
    body.insert(QStringLiteral("items"), items);
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/packing_plans/records"),
                jsonReply(200, body));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/items/records"),
                jsonReply(200, itemsBody(QStringLiteral("owned"))));
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QCOMPARE(channel.packTravelerId(), QStringLiteral("t-first"));
}

void TstPackingChannel::packLastErrorNamesAFailedLogin()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                jsonReply(401, QJsonObject()));
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("failed"));
    QCOMPARE(channel.packLastError(), QStringLiteral("login failed"));
}

void TstPackingChannel::emptyLinesAndGapsAreEmpty()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                jsonReply(200, authBody()));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                jsonReply(200, wardrobeScopes(true)));
    QJsonObject plan = onePlan().value(QStringLiteral("items")).toArray().at(0).toObject();
    plan.insert(QStringLiteral("lines"), QJsonArray());
    plan.insert(QStringLiteral("gaps"), QJsonArray());
    QJsonObject body;
    QJsonArray items;
    items.append(plan);
    body.insert(QStringLiteral("items"), items);
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/packing_plans/records"),
                jsonReply(200, body));
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("empty"));
    QVERIFY(!channel.setPacked(QStringLiteral("i1"), true));
}

void TstPackingChannel::retryPendingRefusesAndDrops()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    AssetChannel first(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&first, dir);
    first.ensurePack();
    QTRY_COMPARE(first.packState(), QStringLiteral("ready"));
    fake.setAutoDeliver(false);
    ArtworkReply hang;
    hang.status = 500;
    fake.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"), hang);
    QVERIFY(first.setPacked(QStringLiteral("i1"), true));

    FakeArtworkTransport secondFake;
    scriptHappyPath(&secondFake);
    ArtworkReply refused;
    refused.status = 403;
    secondFake.script(QStringLiteral("PATCH"),
                      QStringLiteral("/api/collections/items/records/i1"), refused);
    AssetChannel second(secondFake, kPackingDescriptor);
    point(&second, dir);
    QSignalSpy spy(second.channelSignals(), &AssetChannelSignals::writeRefused);
    second.ensurePack();
    QTRY_COMPARE(spy.count(), 1);
    QCOMPARE(second.packWriteMessage(), QStringLiteral("The server refused that."));
}

void TstPackingChannel::travelerStringAndEmptyItemIds()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                jsonReply(200, authBody()));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                jsonReply(200, wardrobeScopes(true)));
    QJsonObject plan = onePlan().value(QStringLiteral("items")).toArray().at(0).toObject();
    plan.insert(QStringLiteral("traveler"), QStringLiteral("t-str"));
    QJsonObject body;
    QJsonArray items;
    items.append(plan);
    body.insert(QStringLiteral("items"), items);
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/packing_plans/records"),
                jsonReply(200, body));
    QJsonObject blank;
    blank.insert(QStringLiteral("id"), QString());
    blank.insert(QStringLiteral("state"), QStringLiteral("owned"));
    QJsonObject item;
    item.insert(QStringLiteral("id"), QStringLiteral("i1"));
    item.insert(QStringLiteral("state"), QStringLiteral("owned"));
    QJsonObject itemsBody;
    QJsonArray itemItems;
    itemItems.append(blank);
    itemItems.append(item);
    itemsBody.insert(QStringLiteral("items"), itemItems);
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/items/records"),
                jsonReply(200, itemsBody));
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QCOMPARE(channel.packTravelerId(), QStringLiteral("t-str"));
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    QVERIFY(!channel.setPacked(QStringLiteral("i1"), true));
}

void TstPackingChannel::twoPendingDropsOneAndKeepsTheOther()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                jsonReply(200, authBody()));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                jsonReply(200, wardrobeScopes(true)));
    QJsonObject line2;
    line2.insert(QStringLiteral("item_id"), QStringLiteral("i2"));
    line2.insert(QStringLiteral("name"), QStringLiteral("Hat"));
    line2.insert(QStringLiteral("decision"), QStringLiteral("include"));
    line2.insert(QStringLiteral("reason"), QStringLiteral("Sun."));
    QJsonObject plan = onePlan().value(QStringLiteral("items")).toArray().at(0).toObject();
    QJsonArray lines = plan.value(QStringLiteral("lines")).toArray();
    lines.append(line2);
    plan.insert(QStringLiteral("lines"), lines);
    QJsonObject body;
    QJsonArray items;
    items.append(plan);
    body.insert(QStringLiteral("items"), items);
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/packing_plans/records"),
                jsonReply(200, body));
    QJsonObject i1;
    i1.insert(QStringLiteral("id"), QStringLiteral("i1"));
    i1.insert(QStringLiteral("state"), QStringLiteral("owned"));
    QJsonObject i2;
    i2.insert(QStringLiteral("id"), QStringLiteral("i2"));
    i2.insert(QStringLiteral("state"), QStringLiteral("owned"));
    QJsonObject itemsBody;
    QJsonArray itemItems;
    itemItems.append(i1);
    itemItems.append(i2);
    itemsBody.insert(QStringLiteral("items"), itemItems);
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/items/records"),
                jsonReply(200, itemsBody));
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    fake.setAutoDeliver(false);
    ArtworkReply ok;
    ok.status = 200;
    fake.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"), ok);
    fake.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i2"), ok);
    QVERIFY(channel.setPacked(QStringLiteral("i1"), true));
    QVERIFY(channel.setPacked(QStringLiteral("i2"), true));
    QCOMPARE(lastGoodDoc(dir).value(QStringLiteral("pendingPatches")).toArray().size(), 2);
    fake.deliverAll();
    QTRY_COMPARE(lastGoodDoc(dir).value(QStringLiteral("pendingPatches")).toArray().size(),
                 0);
}

void TstPackingChannel::missingStateRevertsByRemoval()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    QJsonObject emptyItems;
    emptyItems.insert(QStringLiteral("items"), QJsonArray());
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/items/records"),
                jsonReply(200, emptyItems));
    ArtworkReply gone;
    gone.status = 404;
    fake.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"), gone);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QVERIFY(channel.setPacked(QStringLiteral("i1"), true));
    QTRY_VERIFY(!channel.packItemStates().contains(QStringLiteral("i1")));
}

void TstPackingChannel::scopesArrayBodyStaysIdle()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                jsonReply(200, authBody()));
    ArtworkReply scopes;
    scopes.status = 200;
    scopes.body = QByteArrayLiteral("[]");
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                scopes);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("idle"));
}

void TstPackingChannel::travelerBoolAndBareUserObject()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                jsonReply(200, authBody()));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                jsonReply(200, wardrobeScopes(true)));
    QJsonObject boolPlan = onePlan().value(QStringLiteral("items")).toArray().at(0).toObject();
    boolPlan.insert(QStringLiteral("id"), QStringLiteral("p-bool"));
    boolPlan.insert(QStringLiteral("traveler"), true);
    QJsonObject noUser;
    noUser.insert(QStringLiteral("id"), QStringLiteral("t-none"));
    QJsonObject noUserPlan = onePlan().value(QStringLiteral("items")).toArray().at(0).toObject();
    noUserPlan.insert(QStringLiteral("id"), QStringLiteral("p-none"));
    noUserPlan.insert(QStringLiteral("traveler"), noUser);
    QJsonObject userObj;
    userObj.insert(QStringLiteral("id"), QStringLiteral("u1"));
    QJsonObject traveler;
    traveler.insert(QStringLiteral("id"), QStringLiteral("t-bare"));
    traveler.insert(QStringLiteral("user"), userObj);
    QJsonObject objPlan = onePlan().value(QStringLiteral("items")).toArray().at(0).toObject();
    objPlan.insert(QStringLiteral("id"), QStringLiteral("p-bare"));
    objPlan.insert(QStringLiteral("traveler"), traveler);
    QJsonObject body;
    QJsonArray items;
    items.append(boolPlan);
    items.append(noUserPlan);
    items.append(objPlan);
    body.insert(QStringLiteral("items"), items);
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/packing_plans/records"),
                jsonReply(200, body));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/items/records"),
                jsonReply(200, itemsBody(QStringLiteral("owned"))));
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QCOMPARE(channel.packTravelerId(), QStringLiteral("t-bare"));
}

void TstPackingChannel::artworkSetTravelerWritesNothing()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.setPackTravelerId(QStringLiteral("t1"));
    QCOMPARE(channel.packTravelerId(), QStringLiteral("t1"));
    QVERIFY(!QFile::exists(lastGoodPath(dir)));
}

void TstPackingChannel::retryPendingSkipsBlanksAndRevertsOnZero()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    QTemporaryDir dir;
    AssetChannel first(fake, kPackingDescriptor);
    point(&first, dir);
    first.ensurePack();
    QTRY_COMPARE(first.packState(), QStringLiteral("ready"));
    QJsonObject doc = lastGoodDoc(dir);
    QJsonObject itemStates;
    itemStates.insert(QStringLiteral("i1"), QStringLiteral("packed"));
    doc.insert(QStringLiteral("itemStates"), itemStates);
    QJsonArray pending;
    QJsonObject blankId;
    blankId.insert(QStringLiteral("itemId"), QString());
    blankId.insert(QStringLiteral("state"), QStringLiteral("packed"));
    QJsonObject blankState;
    blankState.insert(QStringLiteral("itemId"), QStringLiteral("i1"));
    blankState.insert(QStringLiteral("state"), QString());
    QJsonObject real;
    real.insert(QStringLiteral("itemId"), QStringLiteral("i1"));
    real.insert(QStringLiteral("state"), QStringLiteral("packed"));
    pending.append(blankId);
    pending.append(blankState);
    pending.append(real);
    doc.insert(QStringLiteral("pendingPatches"), pending);
    QVERIFY(JsonFileStore::write(lastGoodPath(dir), doc));

    FakeArtworkTransport secondFake;
    scriptHappyPath(&secondFake);
    secondFake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/items/records"),
                      jsonReply(200, itemsBody(QStringLiteral("packed"))));
    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("timeout");
    secondFake.script(QStringLiteral("PATCH"),
                      QStringLiteral("/api/collections/items/records/i1"), down);
    AssetChannel second(secondFake, kPackingDescriptor);
    point(&second, dir);
    second.ensurePack();
    QTRY_COMPARE(second.packItemStates().value(QStringLiteral("i1")).toString(),
                 QStringLiteral("owned"));
}

void TstPackingChannel::setPackedStatusZeroReverts()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("timeout");
    fake.script(QStringLiteral("PATCH"),
                QStringLiteral("/api/collections/items/records/i1"), down);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QVERIFY(channel.setPacked(QStringLiteral("i1"), true));
    QTRY_COMPARE(channel.packItemStates().value(QStringLiteral("i1")).toString(),
                 QStringLiteral("owned"));
    QVERIFY(channel.packWriteMessage().isEmpty());
}

void TstPackingChannel::unmatchedTravelerStillIncludesFirstPlan()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    fake.setAutoDeliver(false);
    channel.setPackTravelerId(QStringLiteral("no-such"));
    QVERIFY(channel.setPacked(QStringLiteral("i1"), true));
}

void TstPackingChannel::emptyDecisionLineIsIncluded()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                jsonReply(200, authBody()));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                jsonReply(200, wardrobeScopes(true)));
    QJsonObject plan = onePlan().value(QStringLiteral("items")).toArray().at(0).toObject();
    QJsonObject line;
    line.insert(QStringLiteral("item_id"), QStringLiteral("i1"));
    line.insert(QStringLiteral("name"), QStringLiteral("Navy blazer"));
    line.insert(QStringLiteral("decision"), QString());
    line.insert(QStringLiteral("reason"), QStringLiteral("Evenings."));
    QJsonArray lines;
    lines.append(line);
    plan.insert(QStringLiteral("lines"), lines);
    QJsonObject body;
    QJsonArray items;
    items.append(plan);
    body.insert(QStringLiteral("items"), items);
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/packing_plans/records"),
                jsonReply(200, body));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/items/records"),
                jsonReply(200, itemsBody(QStringLiteral("owned"))));
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("GET"),
                         QStringLiteral("/api/collections/items/records")),
             1);
}

QTEST_MAIN(TstPackingChannel)
#include "tst_packing_channel.moc"
