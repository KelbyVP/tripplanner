// TDD 01 Phase 5 step 5.2, TripPlanner's half: the channel's token is a
// kvp::auth::AuthSession now, not a bare QString.
//
// The defect this closes is real and it is dated. AssetChannel::authenticateThen
// short-circuited on `if (!m_token.isEmpty())`, so a token was re-used for the
// life of the process. PocketBase auth tokens expire; the voyage this app is
// built for runs 2026-09-26 to 2026-10-12. A token minted on embarkation day and
// still being sent on day fifteen makes every artwork, caption, packing and
// memories call 401, and nothing on the client can tell that from a server that
// has gone away - because the one thing that would have cleared the token is
// inside the callback the short-circuit skips.
//
// Nothing here signs anybody in differently: the flow is the same POST, and the
// session only decides whether the token it already holds is still worth
// sending.

#include "TpNoModalDialogs.h"
#include "TpSegmentScript.h"

#include <QtTest>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>
#include <QTemporaryDir>

#include "AssetChannel.h"
#include "AssetLoginPool.h"
#include "DayIdentityDescriptor.h"
#include "OccasionDescriptor.h"
#include "OnboardingService.h"
#include "fake/FakeArtworkTransport.h"

namespace {

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kTripsPath = QStringLiteral("/api/collections/trips/records");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");
const QString kCaptionsPath = QStringLiteral("/api/collections/captions/records");
const QString kOccasionsPath = QStringLiteral("/api/collections/occasions/records");
const QString kHost = QStringLiteral("http://token.test");
const QDate kHalifax(2026, 9, 28);

/// Embarkation day, ship time. Every clock in this file is relative to it.
const QDateTime kEmbark = QDateTime(QDate(2026, 9, 26), QTime(12, 0), Qt::UTC);

QString base64Url(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toBase64(QByteArray::Base64UrlEncoding
                                              | QByteArray::OmitTrailingEquals));
}

/// A PocketBase-shaped auth JWT. The signature is nonsense on purpose: nothing
/// on the client verifies it, and a test that supplied a real one would assert
/// something no production path checks.
QString tokenExpiringAt(const QDateTime &when)
{
    QJsonObject payload;
    payload.insert(QStringLiteral("exp"), double(when.toSecsSinceEpoch()));
    payload.insert(QStringLiteral("id"), QStringLiteral("u1"));
    return base64Url(QByteArrayLiteral("{\"alg\":\"HS256\"}")) + QStringLiteral(".")
           + base64Url(QJsonDocument(payload).toJson(QJsonDocument::Compact))
           + QStringLiteral(".sig");
}

void scriptReply(FakeArtworkTransport &fake, const QString &method, const QString &path,
                 int status, const QByteArray &body)
{
    ArtworkReply reply;
    reply.status = status;
    reply.body = body;
    fake.script(method, path, reply);
}

QByteArray authBody(const QString &token)
{
    QJsonObject record;
    record.insert(QStringLiteral("id"), QStringLiteral("u1"));
    QJsonObject body;
    body.insert(QStringLiteral("token"), token);
    body.insert(QStringLiteral("record"), record);
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

QByteArray listBody(const QJsonArray &items)
{
    QJsonObject body;
    body.insert(QStringLiteral("page"), 1);
    body.insert(QStringLiteral("perPage"), 50);
    body.insert(QStringLiteral("totalPages"), 1);
    body.insert(QStringLiteral("totalItems"), items.size());
    body.insert(QStringLiteral("items"), items);
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

/// One trip and one port day - enough for the identity read to reach `ready`,
/// which is what lets a later refresh start at all.
void scriptCalendar(FakeArtworkTransport &fake)
{
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip-escape"));
    trip.insert(QStringLiteral("name"), QStringLiteral("Norwegian Escape"));
    trip.insert(QStringLiteral("ship"), QStringLiteral("Norwegian Escape"));
    trip.insert(QStringLiteral("reservation"), QStringLiteral("65851725"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26 00:00:00.000Z"));
    trip.insert(QStringLiteral("end"), QStringLiteral("2026-10-12 00:00:00.000Z"));

    QJsonObject day;
    day.insert(QStringLiteral("id"), QStringLiteral("day-03"));
    day.insert(QStringLiteral("date"), QStringLiteral("2026-09-28 00:00:00.000Z"));
    day.insert(QStringLiteral("kind"), QStringLiteral("port"));
    day.insert(QStringLiteral("place_name"), QStringLiteral("Halifax"));
    day.insert(QStringLiteral("country"), QStringLiteral("Canada"));
    day.insert(QStringLiteral("scope"), QStringLiteral("scope-escape"));
    day.insert(QStringLiteral("segment_time_offset_min"), 0);

    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, listBody(QJsonArray{trip}));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(QJsonArray{day}));
    TpSegmentScript::scriptNone(fake);
}

void configure(AssetChannel &channel, const QString &cacheRoot)
{
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(cacheRoot);
    channel.setLiveDateOverride(kHalifax);
}

} // namespace

class TstAssetChannelToken : public QObject
{
    Q_OBJECT

private slots:
    void aLiveTokenIsReusedAndNotReAuthenticated();
    void anExpiredTokenIsReAuthenticatedRatherThanResentForever();
    void aTokenIsReplacedBeforeItDiesNotAsItDies();
    void theReAuthenticatedTokenIsTheOneSentOnTheNextRequest();
    void anOpaqueTokenWithNoExpiryStillWorks();
    void aFailedLoginLeavesNoTokenToSend();
    void tokenIsEmptyBeforeAnyLogin();
    void theCaptionChainAlsoStopsResendingADeadToken();
    void twoChannelsOnOneIdentitySendOneLogin();
    void everyChannelSharingALoginGetsItsOwnResult();
    void channelsOnDifferentIdentitiesNeverShareALogin();
    void aSharedLoginFailureReachesEveryChannel();
    void aChannelWithNoPoolStillLogsInAlone();
    void aSharedLoginIsRemintedOnceWhenItDies();
    void aWaiterIsNotStrandedWhenTheLeaderResetsItsPipeline();
    void aReplacedChainDoesNotResumeWhenItsLoginLands();
    void aDestroyedWaiterIsNotCalledBackWhenTheLoginLands();
    void aSeededBearerRefreshesViaAuthRefreshNeverPasswordGrant();
    void aSeededBearer401RefreshesAndRetriesRequest();
};

void TstAssetChannelToken::aLiveTokenIsReusedAndNotReAuthenticated()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                authBody(tokenExpiringAt(kEmbark.addDays(14))));
    scriptCalendar(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.setClock(FixedClock(kEmbark));

    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);

    channel.refresh();
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= 2);
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
}

void TstAssetChannelToken::anExpiredTokenIsReAuthenticatedRatherThanResentForever()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                authBody(tokenExpiringAt(kEmbark.addDays(14))));
    scriptCalendar(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.setClock(FixedClock(kEmbark));
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);

    // Day fifteen of a seventeen-day crossing.
    channel.setClock(FixedClock(kEmbark.addDays(15)));
    channel.refresh();
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 2);
}

void TstAssetChannelToken::aTokenIsReplacedBeforeItDiesNotAsItDies()
{
    // Defect D-15. The session answered `authenticated` yes right up to the
    // instant of expiry, so a request the channel issued a second before it
    // reached the server after it and came back 401. The next job
    // re-authenticated, so the voyage healed itself - but that job's work was
    // already lost. The session gives the token up a minute early now, and the
    // channel inherits that margin without asking for it.
    //
    // Two channels rather than two refreshes on one: `startIdentity` drops a
    // refresh while one is in flight, so a second refresh on the same channel
    // proves nothing about the clock.
    const QDateTime dies = kEmbark.addDays(1);
    const QString first = tokenExpiringAt(dies);
    const QString second = tokenExpiringAt(kEmbark.addDays(30));

    // Ninety seconds of life left is more than the margin: the token still has
    // time to arrive, so nothing re-authenticates.
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        FakeArtworkTransport fake;
        fake.scriptOnce(QStringLiteral("POST"), kAuthPath, [&] {
            ArtworkReply reply;
            reply.status = 200;
            reply.body = authBody(first);
            return reply;
        }());
        scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200, authBody(second));
        scriptCalendar(fake);

        AssetChannel channel(fake, kDayIdentityDescriptor);
        configure(channel, dir.path());
        channel.setClock(FixedClock(kEmbark));
        channel.ensureIdentity();
        QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));
        QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);

        channel.setClock(FixedClock(dies.addSecs(-90)));
        channel.refresh();
        QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= 2);
        QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
        QCOMPARE(channel.token(), first);
    }

    // Thirty seconds of life left is inside it. The old behaviour sent `first`
    // here and took the 401.
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        FakeArtworkTransport fake;
        fake.scriptOnce(QStringLiteral("POST"), kAuthPath, [&] {
            ArtworkReply reply;
            reply.status = 200;
            reply.body = authBody(first);
            return reply;
        }());
        scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200, authBody(second));
        scriptCalendar(fake);

        AssetChannel channel(fake, kDayIdentityDescriptor);
        configure(channel, dir.path());
        channel.setClock(FixedClock(kEmbark));
        channel.ensureIdentity();
        QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));
        QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);

        channel.setClock(FixedClock(dies.addSecs(-30)));
        channel.refresh();
        QTRY_COMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 2);
        QTRY_COMPARE(channel.token(), second);
    }
}

void TstAssetChannelToken::theReAuthenticatedTokenIsTheOneSentOnTheNextRequest()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    const QString first = tokenExpiringAt(kEmbark.addDays(1));
    const QString second = tokenExpiringAt(kEmbark.addDays(30));
    fake.scriptOnce(QStringLiteral("POST"), kAuthPath, [&] {
        ArtworkReply reply;
        reply.status = 200;
        reply.body = authBody(first);
        return reply;
    }());
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200, authBody(second));
    scriptCalendar(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.setClock(FixedClock(kEmbark));
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));
    QCOMPARE(channel.token(), first);

    channel.setClock(FixedClock(kEmbark.addDays(2)));
    channel.refresh();
    QTRY_COMPARE(channel.token(), second);
    // The token is refreshed the moment the login returns; the request that
    // carries it is one turn later, so wait for THAT before reading bearers.
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= 2);

    // And the bearer the transport actually saw is the new one, not the dead
    // one - a session that re-authenticates but keeps sending the old string
    // would pass every count above and still 401 on the wire.
    const QVector<ArtworkCall> &calls = fake.calls();
    QString lastBearer;
    for (const ArtworkCall &call : calls) {
        if (call.url.path() == kDaysPath)
            lastBearer = call.bearer;
    }
    QCOMPARE(lastBearer, second);
}

void TstAssetChannelToken::anOpaqueTokenWithNoExpiryStillWorks()
{
    // Not every auth scheme hands back a JWT, and the session cannot invent an
    // expiry it was never told. An opaque token is held, not refused.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200, authBody(QStringLiteral("tok-1")));
    scriptCalendar(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.setClock(FixedClock(kEmbark));
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));
    QCOMPARE(channel.token(), QStringLiteral("tok-1"));

    channel.setClock(FixedClock(kEmbark.addYears(1)));
    channel.refresh();
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= 2);
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
}

void TstAssetChannelToken::aFailedLoginLeavesNoTokenToSend()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401, QByteArrayLiteral("{}"));
    scriptCalendar(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.setClock(FixedClock(kEmbark));
    channel.ensureIdentity();
    QTRY_VERIFY(fake.count(QStringLiteral("POST"), kAuthPath) >= 1);
    QVERIFY(channel.token().isEmpty());
}

void TstAssetChannelToken::tokenIsEmptyBeforeAnyLogin()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kDayIdentityDescriptor);
    QVERIFY(channel.token().isEmpty());
}

void TstAssetChannelToken::theCaptionChainAlsoStopsResendingADeadToken()
{
    // The caption chain reached the SAME defect by a second door. `startCaption`
    // held its own copy of the handshake, short-circuiting on
    // `if (!m_token.isEmpty())` and writing m_token without telling the session
    // - so step 5.2 fixed one of two copies, and a caption on day fifteen still
    // carried a token that died on day one. There is one handshake now.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    const QString minted = tokenExpiringAt(kEmbark.addDays(1));
    const QString reminted = tokenExpiringAt(kEmbark.addDays(30));
    fake.scriptOnce(QStringLiteral("POST"), kAuthPath, [&] {
        ArtworkReply reply;
        reply.status = 200;
        reply.body = authBody(minted);
        return reply;
    }());
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200, authBody(reminted));
    scriptCalendar(fake);
    // An approved caption already on the server, so the chain ends at `ready`
    // and the second ensure starts from a clean queue rather than a poll.
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"c1\",\"status\":\"approved\","
                                  "\"role\":\"hero\",\"text\":\"We sat on the rail.\"}]}"));

    AssetChannel channel(fake, kCaptionDescriptor);
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("caption-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(dir.path());
    channel.setVisibleDate(kHalifax);

    channel.setClock(FixedClock(kEmbark));
    channel.ensureHeroCaption();
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kCaptionsPath) >= 1);

    // Day fifteen of a seventeen-day crossing: the minted token is long dead.
    channel.setClock(FixedClock(kEmbark.addDays(15)));
    channel.ensureHeroCaption();
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 2);

    // And the caption request that follows carries the new bearer, not the
    // corpse - a re-login that left m_token behind would pass the count above.
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kCaptionsPath) >= 2);
    QString lastBearer;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.url.path() == kCaptionsPath)
            lastBearer = call.bearer;
    }
    QCOMPARE(lastBearer, reminted);
}

// Defect D-16. One AssetChannel per asset type, seven of them on one session,
// and the login was a private act of each: every channel asked its own session
// "am I authenticated?", every one answered no, and every one POSTed. Five of
// the seven carry the SAME credentials (artwork, captions, identity, occasions,
// group - ArtworkSession only splits packing and memories off, Brief 17 K4 and
// Brief 18), so a cold start signed the same traveler in five times. Production
// logged each one, which is why /api/logs carries a run of "Failed to send
// login alert" rows where a person signed in once.
//
// Nothing here queues a channel behind another channel's work. The channels
// share the ONE login for an identity and nothing else, and a channel whose
// credentials differ still logs in for itself - that is the next test but one,
// and it is the reason the pool is keyed by identity rather than being one
// session for the whole app.

/// The occasions channel of ArtworkSession's wiring: same host, same traveler,
/// its own descriptor.
void configureOccasions(AssetChannel &channel, const QString &cacheRoot)
{
    configure(channel, cacheRoot);
    channel.setOccasionDay(kHalifax, QStringLiteral("day-03"), QString());
}

void TstAssetChannelToken::twoChannelsOnOneIdentitySendOneLogin()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                authBody(tokenExpiringAt(kEmbark.addDays(14))));
    scriptCalendar(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, listBody(QJsonArray{}));

    AssetLoginPool pool;
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    identity.setLoginPool(&pool);
    occasions.setLoginPool(&pool);
    configure(identity, dir.path());
    configureOccasions(occasions, dir.path());
    identity.setClock(FixedClock(kEmbark));
    occasions.setClock(FixedClock(kEmbark));

    // Both start in the same turn of the event loop, which is what a cold start
    // does: neither reply has arrived when the second channel asks.
    identity.ensureIdentity();
    occasions.ensureOccasions();

    QTRY_COMPARE(identity.identityState(), QStringLiteral("ready"));
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kOccasionsPath) >= 1);
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    QCOMPARE(pool.identities(), 1);
}

void TstAssetChannelToken::everyChannelSharingALoginGetsItsOwnResult()
{
    // The joining channel is not merely spared a POST: it holds the token, so
    // its own request carries the bearer. A gate that swallowed the result
    // would leave the second channel silent, which is worse than the duplicate.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    const QString minted = tokenExpiringAt(kEmbark.addDays(14));
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200, authBody(minted));
    scriptCalendar(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, listBody(QJsonArray{}));

    AssetLoginPool pool;
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    identity.setLoginPool(&pool);
    occasions.setLoginPool(&pool);
    configure(identity, dir.path());
    configureOccasions(occasions, dir.path());
    identity.setClock(FixedClock(kEmbark));
    occasions.setClock(FixedClock(kEmbark));

    identity.ensureIdentity();
    occasions.ensureOccasions();
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kOccasionsPath) >= 1);

    QString occasionBearer;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.url.path() == kOccasionsPath)
            occasionBearer = call.bearer;
    }
    QCOMPARE(occasionBearer, minted);
}

void TstAssetChannelToken::channelsOnDifferentIdentitiesNeverShareALogin()
{
    // Brief 17 K4 and Brief 18: packing and memories are separate identities,
    // and `checkinActorAllowed` reads the email off the login. A channel that
    // rode another channel's token would act as the wrong traveler - the exact
    // scope-crossing accident the access-control contract exists to stop. The
    // pool is keyed by identity for that reason, and one entry per identity is
    // the assertion.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                authBody(tokenExpiringAt(kEmbark.addDays(14))));
    scriptCalendar(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, listBody(QJsonArray{}));

    AssetLoginPool pool;
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    identity.setLoginPool(&pool);
    occasions.setLoginPool(&pool);
    configure(identity, dir.path());
    configureOccasions(occasions, dir.path());
    occasions.setEmail(QStringLiteral("packing-client@tripplanner.local"));
    identity.setClock(FixedClock(kEmbark));
    occasions.setClock(FixedClock(kEmbark));

    identity.ensureIdentity();
    occasions.ensureOccasions();
    QTRY_COMPARE(identity.identityState(), QStringLiteral("ready"));
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kOccasionsPath) >= 1);

    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 2);
    QCOMPARE(pool.identities(), 2);

    // And the second identity's request is signed by its own login, not by
    // whichever channel happened to reach the server first.
    QStringList identities;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.url.path() == kAuthPath)
            identities.append(QJsonDocument::fromJson(call.json).object()
                                  .value(QStringLiteral("identity")).toString());
    }
    identities.sort();
    QCOMPARE(identities, QStringList({QStringLiteral("artwork-client@tripplanner.local"),
                                      QStringLiteral("packing-client@tripplanner.local")}));
}

void TstAssetChannelToken::aSharedLoginFailureReachesEveryChannel()
{
    // K4: a failed login is a state each channel paints for itself. The waiter
    // must be told, or it sits at `checking` forever with no request in the air
    // and no error - a hang no retry ever clears.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401,
                QByteArrayLiteral("{\"message\":\"Failed to authenticate.\"}"));
    scriptCalendar(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, listBody(QJsonArray{}));

    AssetLoginPool pool;
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    identity.setLoginPool(&pool);
    occasions.setLoginPool(&pool);
    configure(identity, dir.path());
    configureOccasions(occasions, dir.path());
    identity.setClock(FixedClock(kEmbark));
    occasions.setClock(FixedClock(kEmbark));

    identity.ensureIdentity();
    occasions.ensureOccasions();

    QTRY_COMPARE(identity.identityState(), QStringLiteral("failed"));
    QTRY_COMPARE(occasions.occasionState(), QStringLiteral("failed"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);
}

void TstAssetChannelToken::aChannelWithNoPoolStillLogsInAlone()
{
    // A channel nobody wired to a pool keeps its own login. Every test in this
    // tree builds one that way, and so does any caller that holds a channel
    // outside ArtworkSession.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                authBody(tokenExpiringAt(kEmbark.addDays(14))));
    scriptCalendar(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, listBody(QJsonArray{}));

    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    configure(identity, dir.path());
    configureOccasions(occasions, dir.path());
    identity.setClock(FixedClock(kEmbark));
    occasions.setClock(FixedClock(kEmbark));

    identity.ensureIdentity();
    occasions.ensureOccasions();
    QTRY_COMPARE(identity.identityState(), QStringLiteral("ready"));
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kOccasionsPath) >= 1);
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 2);
}

void TstAssetChannelToken::aSharedLoginIsRemintedOnceWhenItDies()
{
    // The shared entry expires like any other session, and the re-mint is one
    // POST for every channel on it - the D-15 margin and the D-16 gate on the
    // same token, which is where a gate that never reopened would show up.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    fake.scriptOnce(QStringLiteral("POST"), kAuthPath, [&] {
        ArtworkReply reply;
        reply.status = 200;
        reply.body = authBody(tokenExpiringAt(kEmbark.addDays(1)));
        return reply;
    }());
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                authBody(tokenExpiringAt(kEmbark.addDays(30))));
    scriptCalendar(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, listBody(QJsonArray{}));

    AssetLoginPool pool;
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    identity.setLoginPool(&pool);
    occasions.setLoginPool(&pool);
    configure(identity, dir.path());
    configureOccasions(occasions, dir.path());
    identity.setClock(FixedClock(kEmbark));
    occasions.setClock(FixedClock(kEmbark));

    identity.ensureIdentity();
    occasions.ensureOccasions();
    QTRY_COMPARE(identity.identityState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);

    // Two days on: the first token is dead, and both channels ask again.
    identity.setClock(FixedClock(kEmbark.addDays(2)));
    occasions.setClock(FixedClock(kEmbark.addDays(2)));
    identity.refresh();
    occasions.refreshOccasions();
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 2);
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= 2);
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 2);
}

void TstAssetChannelToken::aWaiterIsNotStrandedWhenTheLeaderResetsItsPipeline()
{
    // The hazard the coalescing introduces, and the reason the login is kept
    // across a chain reset. `resetPipeline` drops every request of the chain it
    // replaces, and the login used to be one of them. Once N channels wait on
    // one login, cancelling it strands all of them on a run that never settles:
    // no request in the air, no error, no retry. The caption channel's own
    // three-ensure path made no request at all under the first cut of this fix.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                authBody(tokenExpiringAt(kEmbark.addDays(14))));
    scriptCalendar(fake);
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200, listBody(QJsonArray{}));

    AssetLoginPool pool;
    AssetChannel captions(fake, kCaptionDescriptor);
    AssetChannel identity(fake, kDayIdentityDescriptor);
    captions.setLoginPool(&pool);
    identity.setLoginPool(&pool);
    configure(captions, dir.path());
    configure(identity, dir.path());
    captions.setVisibleDate(kHalifax);
    captions.setClock(FixedClock(kEmbark));
    identity.setClock(FixedClock(kEmbark));

    // The caption channel leads the login; the identity channel joins it.
    captions.ensureHeroCaption();
    identity.ensureIdentity();
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);

    // A second ensure replaces the first chain, and takes the whole chain's
    // requests with it - but not the login the other channel is waiting on.
    captions.ensureHeroCaption();
    fake.setAutoDeliver(true);
    fake.deliverAll();

    QTRY_COMPARE(identity.identityState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
}

void TstAssetChannelToken::aReplacedChainDoesNotResumeWhenItsLoginLands()
{
    // The other half of keeping the login across a chain reset. The login now
    // outlives the chain that started it, so its continuation has to know the
    // chain is gone: three ensures in one turn of the event loop are three
    // continuations on one login, and without the check all three resume and
    // three chains walk the same channel's state at once. Only the last ensure
    // is a live chain, which is what `resetPipeline` has always meant.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                authBody(tokenExpiringAt(kEmbark.addDays(14))));
    scriptCalendar(fake);
    scriptReply(fake, QStringLiteral("GET"), kCaptionsPath, 200, listBody(QJsonArray{}));

    AssetChannel captions(fake, kCaptionDescriptor);
    configure(captions, dir.path());
    captions.setVisibleDate(kHalifax);
    captions.setClock(FixedClock(kEmbark));

    captions.ensureHeroCaption();
    captions.ensureHeroCaption();
    captions.ensureHeroCaption();
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);

    fake.setAutoDeliver(true);
    fake.deliverAll();

    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kCaptionsPath) >= 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kCaptionsPath), 1);
}

void TstAssetChannelToken::aDestroyedWaiterIsNotCalledBackWhenTheLoginLands()
{
    // A waiter's continuation used to live in that channel's own router, which
    // its destructor clears. Parked on a SHARED login it does not: the request
    // belongs to whichever channel led, so a channel destroyed while it waits is
    // still on the list the settle walks, and the callback would reach through a
    // pointer to an object that is gone. The pool is what created that, so the
    // guard belongs beside it.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                authBody(tokenExpiringAt(kEmbark.addDays(14))));
    scriptCalendar(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, listBody(QJsonArray{}));

    AssetLoginPool pool;
    AssetChannel identity(fake, kDayIdentityDescriptor);
    identity.setLoginPool(&pool);
    configure(identity, dir.path());
    identity.setClock(FixedClock(kEmbark));

    {
        AssetChannel occasions(fake, kOccasionDescriptor);
        occasions.setLoginPool(&pool);
        configureOccasions(occasions, dir.path());
        occasions.setClock(FixedClock(kEmbark));

        identity.ensureIdentity();   // leads the login
        occasions.ensureOccasions(); // joins it
        QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    } // and is gone before the reply arrives

    fake.setAutoDeliver(true);
    fake.deliverAll();

    QTRY_COMPARE(identity.identityState(), QStringLiteral("ready"));
    // The dead waiter issued nothing: it is not merely un-crashed, it is not run.
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
}

void TstAssetChannelToken::aSeededBearerRefreshesViaAuthRefreshNeverPasswordGrant()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlanner"));
    QCoreApplication::setApplicationName(QStringLiteral("TripPlanner"));

    const QString refreshPath = QStringLiteral("/api/collections/users/auth-refresh");
    const QString initialJwt = tokenExpiringAt(kEmbark.addDays(1));
    const QString refreshedJwt = tokenExpiringAt(kEmbark.addDays(30));

    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), refreshPath, 200, authBody(refreshedJwt));
    scriptCalendar(fake);

    OnboardingService::updateStoredAuthToken(initialJwt);

    AssetLoginPool pool;
    AssetChannel channel(fake, kDayIdentityDescriptor);
    channel.setLoginPool(&pool);
    channel.setBaseUrl(kHost);
    channel.setCacheRoot(dir.path());
    channel.setLiveDateOverride(kHalifax);
    channel.setClock(FixedClock(kEmbark));
    channel.setBearerToken(initialJwt, QStringLiteral("u1"));

    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 0);
    QCOMPARE(fake.count(QStringLiteral("POST"), refreshPath), 0);

    // Advance past JWT expiry: must call /auth-refresh with Bearer header, never /auth-with-password.
    channel.setClock(FixedClock(kEmbark.addDays(2)));
    channel.refresh();
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), refreshPath), 1);
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 0);
    QTRY_COMPARE(channel.token(), refreshedJwt);
    QCOMPARE(OnboardingService::storedAuthToken(), refreshedJwt);

    OnboardingService::updateStoredAuthToken(QString());
}

void TstAssetChannelToken::aSeededBearer401RefreshesAndRetriesRequest()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlanner"));
    QCoreApplication::setApplicationName(QStringLiteral("TripPlanner"));

    const QString refreshPath = QStringLiteral("/api/collections/users/auth-refresh");
    const QString initialJwt = tokenExpiringAt(kEmbark.addDays(14));
    const QString refreshedJwt = tokenExpiringAt(kEmbark.addDays(30));

    FakeArtworkTransport fake;
    ArtworkReply unauthorized;
    unauthorized.status = 401;
    unauthorized.body = QByteArrayLiteral("{\"message\":\"unauthorized\"}");
    fake.scriptOnce(QStringLiteral("GET"), kTripsPath, unauthorized);
    scriptCalendar(fake);
    scriptReply(fake, QStringLiteral("POST"), refreshPath, 200, authBody(refreshedJwt));

    AssetChannel channel(fake, kDayIdentityDescriptor);
    channel.setBaseUrl(kHost);
    channel.setCacheRoot(dir.path());
    channel.setLiveDateOverride(kHalifax);
    channel.setClock(FixedClock(kEmbark));
    channel.setBearerToken(initialJwt, QStringLiteral("u1"));

    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("POST"), refreshPath), 1);
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 0);
    QCOMPARE(OnboardingService::storedAuthToken(), refreshedJwt);

    OnboardingService::updateStoredAuthToken(QString());
}

QTEST_MAIN(TstAssetChannelToken)
#include "tst_asset_channel_token.moc"
