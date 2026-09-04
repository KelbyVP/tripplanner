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

#include <QtTest>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include "AssetChannel.h"
#include "DayIdentityDescriptor.h"
#include "fake/FakeArtworkTransport.h"

namespace {

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kTripsPath = QStringLiteral("/api/collections/trips/records");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");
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
    day.insert(QStringLiteral("port_name"), QStringLiteral("Halifax"));
    day.insert(QStringLiteral("country"), QStringLiteral("Canada"));
    day.insert(QStringLiteral("scope"), QStringLiteral("scope-escape"));
    day.insert(QStringLiteral("ship_time_offset_min"), 0);

    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, listBody(QJsonArray{trip}));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(QJsonArray{day}));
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
    void theReAuthenticatedTokenIsTheOneSentOnTheNextRequest();
    void anOpaqueTokenWithNoExpiryStillWorks();
    void aFailedLoginLeavesNoTokenToSend();
    void tokenIsEmptyBeforeAnyLogin();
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
    channel.setNowForTest(kEmbark);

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
    channel.setNowForTest(kEmbark);
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);

    // Day fifteen of a seventeen-day crossing.
    channel.setNowForTest(kEmbark.addDays(15));
    channel.refresh();
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 2);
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
    channel.setNowForTest(kEmbark);
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));
    QCOMPARE(channel.token(), first);

    channel.setNowForTest(kEmbark.addDays(2));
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
    channel.setNowForTest(kEmbark);
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));
    QCOMPARE(channel.token(), QStringLiteral("tok-1"));

    channel.setNowForTest(kEmbark.addYears(1));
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
    channel.setNowForTest(kEmbark);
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

QTEST_MAIN(TstAssetChannelToken)
#include "tst_asset_channel_token.moc"
