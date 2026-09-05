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
    void canEditFalseDecidesNothing();
    void thePackChannelPatchesNothingAtAll();
    void descriptorOpsCoverTheWardrobeAndCacheEdges();
    void archivedIsDroppedAndActiveBeatsDraft();
    void lastGoodSurvivesAuthStatusZero();
    void emptyPlanListIsHonestEmptyAndClearsLastGood();
    void nonWardrobeMemberMakesNoPlansCall();
    void setTravelerIdReloadsTheSelectedPlan();
    void errorRepliesFinishThePack();
    void artworkDescriptorEnsurePackIsANoOp();
    void inFlightEnsureDoesNotDoubleStart();
    void expandUserPicksTheMatchingTraveler();
    void unmatchedUserFallsBackToFirstPlan();
    void packLastErrorNamesAFailedLogin();
    void emptyLinesAndGapsAreEmpty();
    void scopesArrayBodyStaysIdle();
    void travelerBoolAndBareUserObject();
    void artworkSetTravelerWritesNothing();
    void unmatchedTravelerStillIncludesFirstPlan();
    void emptyDecisionLineIsIncluded();
    void itemStatesComeFromThePlanAndNoItemsGetIsMade();
    void packTapStatesDecidesAndWritesNothing();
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

/// `onePlan()` with the D-1 column on it: `packing_plans.item_states`, the
/// per-trip map migration 020 step 1.20 moved the state onto.
QJsonObject planBodyWithStates(const QString &state)
{
    QJsonObject body = onePlan();
    QJsonArray items = body.value(QStringLiteral("items")).toArray();
    QJsonObject plan = items.at(0).toObject();
    QJsonObject states;
    states.insert(QStringLiteral("i1"), state);
    plan.insert(QStringLiteral("item_states"), states);
    plan.insert(QStringLiteral("rev"), 3);
    items.replace(0, plan);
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
                 jsonReply(200, planBodyWithStates(QStringLiteral("owned"))));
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
    QVERIFY(channel.packTapStates(QJsonObject(), QStringLiteral("i1"), true).isEmpty());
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


void TstPackingChannel::canEditFalseDecidesNothing()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake, false);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QVERIFY(!channel.packCanEdit());
    QVERIFY(channel.packTapStates(channel.packItemStates(), QStringLiteral("i1"), true)
                .isEmpty());
}


// D-1. The pack channel is a READ channel now. Brief 17 K9 forbade a PATCH of
// `packing_plans`; the `items.state` write it allowed instead went with the
// column, so nothing but GET (and the login POST) may leave here.
void TstPackingChannel::thePackChannelPatchesNothingAtAll()
{
    FakeArtworkTransport fake;
    scriptHappyPath(&fake);
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QVERIFY(!channel.packTapStates(channel.packItemStates(), QStringLiteral("i1"), true)
                 .isEmpty());
    QVERIFY(fake.calls().size() > 0);
    for (const ArtworkCall &call : fake.calls()) {
        QVERIFY2(call.method != QLatin1String("PATCH"),
                 qPrintable(call.method + QLatin1Char(' ') + call.url.path()));
        QVERIFY2(call.method != QLatin1String("PUT"),
                 qPrintable(call.method + QLatin1Char(' ') + call.url.path()));
    }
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

    // D-1. The state is a field of the plan row, and a plan carrying none says
    // so with an empty map rather than a guess.
    QJsonObject planStates;
    planStates.insert(QStringLiteral("i1"), QStringLiteral("packed"));
    QJsonObject planRow;
    planRow.insert(QStringLiteral("item_states"), planStates);
    QCOMPARE(pack.statesOf(planRow).value(QStringLiteral("i1")).toString(),
             QStringLiteral("packed"));
    QVERIFY(pack.statesOf(QJsonObject()).isEmpty());
    const QStringList include{QStringLiteral("i1")};
    QCOMPARE(pack.tapStates(QJsonObject(), include, QStringLiteral("i1"), true)
                 .value(QStringLiteral("i1"))
                 .toString(),
             QStringLiteral("packed"));
    QVERIFY(pack.tapStates(planStates, include, QStringLiteral("i1"), true).isEmpty());
    QVERIFY(pack.tapStates(planStates, include, QStringLiteral("i9"), true).isEmpty());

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
    QVERIFY(second.packTapStates(QJsonObject(), QStringLiteral("i1"), true).isEmpty());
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


void TstPackingChannel::errorRepliesFinishThePack()
{
    struct Case {
        int scopes;
        int plans;
        const char *state;
    };
    const Case cases[] = {
        {0, 200, "offline"},
        {401, 200, "failed"},
        {500, 200, "failed"},
        {200, 0, "offline"},
        {200, 401, "failed"},
        {200, 404, "empty"},
        {200, 500, "failed"},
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
                    jsonReply(row.plans, planBodyWithStates(QStringLiteral("owned"))));
        AssetChannel channel(fake, kPackingDescriptor);
        QTemporaryDir dir;
        point(&channel, dir);
        channel.ensurePack();
        QTRY_COMPARE(channel.packState(), QString::fromLatin1(row.state));
    }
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
    QVERIFY(channel.packTapStates(QJsonObject(), QStringLiteral("i1"), true).isEmpty());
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
    QVERIFY(!channel.packTapStates(channel.packItemStates(), QStringLiteral("i1"), true)
                 .isEmpty());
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
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    QCOMPARE(channel.packIncludeIds(), QStringList{QStringLiteral("i1")});
}

// D-1. Migration 020 step 1.20 deletes `items.state` and moves per-trip state
// to `packing_plans.item_states`. The plan row is the only source now, so the
// GET that existed to read the deleted column is gone with it.
void TstPackingChannel::itemStatesComeFromThePlanAndNoItemsGetIsMade()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                jsonReply(200, authBody()));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                jsonReply(200, wardrobeScopes(true)));
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/packing_plans/records"),
                jsonReply(200, planBodyWithStates(QStringLiteral("packed"))));
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));

    QCOMPARE(channel.packItemStates().value(QStringLiteral("i1")).toString(),
             QStringLiteral("packed"));
    QCOMPARE(fake.count(QStringLiteral("GET"),
                        QStringLiteral("/api/collections/items/records")),
             0);
}

// The tap is a DECISION now, not a write: Brief 17 K9's rules over the states
// on screen, answering with the whole new map. Who carries it to a server is
// `DayTripRepository`'s question, and the answer is the shared write queue.
void TstPackingChannel::packTapStatesDecidesAndWritesNothing()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"),
                jsonReply(200, authBody()));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                jsonReply(200, wardrobeScopes(true)));
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/packing_plans/records"),
                jsonReply(200, planBodyWithStates(QStringLiteral("owned"))));
    AssetChannel channel(fake, kPackingDescriptor);
    QTemporaryDir dir;
    point(&channel, dir);
    channel.ensurePack();
    QTRY_COMPARE(channel.packState(), QStringLiteral("ready"));
    const int before = channel.packItemStates().size();
    QCOMPARE(before, 1);

    const QJsonObject states = channel.packItemStates();
    const QJsonObject packed =
        channel.packTapStates(states, QStringLiteral("i1"), true);
    QCOMPARE(packed.value(QStringLiteral("i1")).toString(), QStringLiteral("packed"));
    // The whole map, so the caller writes one JSON field rather than a patch of it.
    QCOMPARE(packed.size(), 1);
    // Unchanged: a decision writes nothing, here or anywhere.
    QCOMPARE(channel.packItemStates().value(QStringLiteral("i1")).toString(),
             QStringLiteral("owned"));

    // Refusals, each answering with nothing at all.
    QVERIFY(channel.packTapStates(packed, QStringLiteral("i1"), true).isEmpty());
    QVERIFY(channel.packTapStates(states, QStringLiteral("i9"), true).isEmpty());
    QVERIFY(channel.packTapStates(states, QString(), true).isEmpty());
    QJsonObject worn;
    worn.insert(QStringLiteral("i1"), QStringLiteral("worn"));
    QVERIFY(channel.packTapStates(worn, QStringLiteral("i1"), false).isEmpty());
    QJsonObject toBuy;
    toBuy.insert(QStringLiteral("i1"), QStringLiteral("to_buy"));
    QVERIFY(channel.packTapStates(toBuy, QStringLiteral("i1"), true).isEmpty());

    QCOMPARE(channel.packTapStates(packed, QStringLiteral("i1"), false)
                 .value(QStringLiteral("i1"))
                 .toString(),
             QStringLiteral("owned"));
    QCOMPARE(fake.count(QStringLiteral("PATCH"),
                        QStringLiteral("/api/collections/items/records/i1")),
             0);
}

QTEST_MAIN(TstPackingChannel)
#include "tst_packing_channel.moc"
