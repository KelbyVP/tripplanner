#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimeZone>

#include "../AssetLoginPool.h"
#include "../TravelItemsRemote.h"
#include "fake/FakeArtworkTransport.h"

namespace {

QString base64Url(const QByteArray &bytes)
{
    return QString::fromLatin1(bytes.toBase64(QByteArray::Base64UrlEncoding
                                              | QByteArray::OmitTrailingEquals));
}

QString tokenExpiringAt(const QDateTime &when)
{
    QJsonObject payload;
    payload.insert(QStringLiteral("exp"), double(when.toSecsSinceEpoch()));
    payload.insert(QStringLiteral("id"), QStringLiteral("u1"));
    return base64Url(QByteArrayLiteral("{\"alg\":\"none\"}")) + QStringLiteral(".")
           + base64Url(QJsonDocument(payload).toJson(QJsonDocument::Compact))
           + QStringLiteral(".sig");
}

QByteArray authBody(const QString &token)
{
    QJsonObject record;
    record.insert(QStringLiteral("id"), QStringLiteral("u1"));
    QJsonObject auth;
    auth.insert(QStringLiteral("token"), token);
    auth.insert(QStringLiteral("record"), record);
    return QJsonDocument(auth).toJson(QJsonDocument::Compact);
}

void script(FakeArtworkTransport &fake, const QString &method, const QString &path,
            int status, const QByteArray &body, const QString &error = QString())
{
    ArtworkReply reply;
    reply.status = status;
    reply.body = body;
    reply.error = error;
    fake.script(method, path, reply);
}

struct Done {
    bool called{false};
    bool ok{false};
    QString error;
    QJsonArray items;
};

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kRecordsPath = QStringLiteral("/api/collections/trip_items/records");

} // namespace

class TstTravelItemsRemote : public QObject
{
    Q_OBJECT

private slots:
    void noEndpointRefusesBeforeARequest();
    void aMissingRouterIsNoEndpoint();
    void anEmptyPasswordStillReads();
    void aTransportFailureNamesTheError();
    void aLoginHttpErrorFailsClosed();
    void anUnusableTokenFailsClosed();
    void aSecondReadReusesTheSession();
    void aFailedLoginSettlesEveryWaiter();
    void anHttpErrorWithoutABodyNamesTheStatus();
    void aListThatIsNotAnObjectIsInvalid();
    void aCreateAsksTheIdentityScope();
    void aBlankIdentityScopeDoesNotPost();
    void anUpdatePatchesTheRecord();
    void aDeleteReportsTheStatus();
    void nullContinuationsDoNotCrash();
    void aBlankTripIdLeavesTheConfiguredTrip();
    void aFailedLoginFailsASaveAndADeleteWithoutSendingThem();
    void aRefusedCreateAndAPatchRefusedNameTheirStatus();
    void aFailedLoginWithNoContinuationIsQuiet();
    void onboardingJwtBearerFallbackAuthenticatesWithoutPassword();
    void deviceHeaderAnd401BearerRefreshPropagateAcrossCrud();
};

void TstTravelItemsRemote::noEndpointRefusesBeforeARequest()
{
    TravelItemsRemote remote;
    Done refresh;
    remote.refresh([&](bool ok, const QString &error, const QJsonArray &) {
        refresh.called = true;
        refresh.ok = ok;
        refresh.error = error;
    });
    QVERIFY(refresh.called);
    QVERIFY(!refresh.ok);
    QCOMPARE(refresh.error, QStringLiteral("no endpoint"));

    Done pushed;
    remote.push(QJsonObject(), QStringLiteral("id"), true,
                [&](bool ok, const QString &error) {
                    pushed.called = true;
                    pushed.ok = ok;
                    pushed.error = error;
                });
    QVERIFY(pushed.called);
    QVERIFY(!pushed.ok);

    Done removed;
    remote.remove(QStringLiteral("id"), [&](bool ok, const QString &error) {
        removed.called = true;
        removed.ok = ok;
        removed.error = error;
    });
    QVERIFY(removed.called);
    QVERIFY(!removed.ok);
    QVERIFY(!remote.hasEndpoint());
}

void TstTravelItemsRemote::aMissingRouterIsNoEndpoint()
{
    TravelItemsRemote remote;
    remote.setBaseUrl(QStringLiteral("  http://records.example  "));
    QVERIFY(remote.hasEndpoint());
    Done done;
    remote.refresh([&](bool ok, const QString &error, const QJsonArray &) {
        done.called = true;
        done.ok = ok;
        done.error = error;
    });
    QVERIFY(done.called);
    QVERIFY(!done.ok);
    QCOMPARE(done.error, QStringLiteral("no endpoint"));
}

void TstTravelItemsRemote::anEmptyPasswordStillReads()
{
    FakeArtworkTransport fake;
    script(fake, QStringLiteral("GET"), kRecordsPath, 200,
           QByteArrayLiteral("{\"items\":[{\"id\":\"a\"}]}"));
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    remote.setRecordsUrlOverride(QString());
    Done done;
    remote.refresh([&](bool ok, const QString &error, const QJsonArray &items) {
        done.called = true;
        done.ok = ok;
        done.error = error;
        done.items = items;
    });
    QTRY_VERIFY(done.called);
    QVERIFY(done.ok);
    QCOMPARE(done.items.size(), 1);
    QCOMPARE(fake.calls().constLast().bearer, QString());
}

void TstTravelItemsRemote::aTransportFailureNamesTheError()
{
    FakeArtworkTransport fake;
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    remote.setLoginPool(nullptr);
    AssetLoginPool pool;
    remote.setLoginPool(&pool);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    remote.setIdentity(QStringLiteral("  ada@trip.test  "), QStringLiteral("secret"));
    Done done;
    remote.refresh([&](bool ok, const QString &error, const QJsonArray &) {
        done.called = true;
        done.ok = ok;
        done.error = error;
    });
    QTRY_VERIFY(done.called);
    QVERIFY(!done.ok);
    QCOMPARE(done.error, QStringLiteral("no scripted reply"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    const QJsonObject sent = QJsonDocument::fromJson(fake.calls().constFirst().json).object();
    QCOMPARE(sent.value(QStringLiteral("identity")).toString(), QStringLiteral("ada@trip.test"));
}

void TstTravelItemsRemote::aLoginHttpErrorFailsClosed()
{
    FakeArtworkTransport fake;
    script(fake, QStringLiteral("POST"), kAuthPath, 401, QByteArrayLiteral("{}"));
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    AssetLoginPool pool;
    remote.setLoginPool(&pool);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    remote.setIdentity(QStringLiteral("ada@trip.test"), QStringLiteral("secret"));
    Done done;
    remote.refresh([&](bool ok, const QString &error, const QJsonArray &) {
        done.called = true;
        done.ok = ok;
        done.error = error;
    });
    QTRY_VERIFY(done.called);
    QVERIFY(!done.ok);
    QCOMPARE(done.error, QStringLiteral("login failed"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kRecordsPath), 0);
}

void TstTravelItemsRemote::anUnusableTokenFailsClosed()
{
    FakeArtworkTransport fake;
    script(fake, QStringLiteral("POST"), kAuthPath, 200, authBody(QString()));
    TravelItemsRemote emptyToken;
    emptyToken.setTransport(&fake);
    AssetLoginPool pool;
    emptyToken.setLoginPool(&pool);
    emptyToken.setBaseUrl(QStringLiteral("http://records.example"));
    emptyToken.setIdentity(QStringLiteral("ada@trip.test"), QStringLiteral("secret"));
    Done empty;
    emptyToken.refresh([&](bool ok, const QString &error, const QJsonArray &) {
        empty.called = true;
        empty.ok = ok;
        empty.error = error;
    });
    QTRY_VERIFY(empty.called);
    QVERIFY(!empty.ok);
    QCOMPARE(empty.error, QStringLiteral("login failed"));

    FakeArtworkTransport expiredFake;
    script(expiredFake, QStringLiteral("POST"), kAuthPath, 200,
           authBody(tokenExpiringAt(QDateTime::currentDateTimeUtc().addSecs(-3600))));
    TravelItemsRemote expired;
    expired.setTransport(&expiredFake);
    AssetLoginPool expiredPool;
    expired.setLoginPool(&expiredPool);
    expired.setBaseUrl(QStringLiteral("http://records.example"));
    expired.setIdentity(QStringLiteral("ada@trip.test"), QStringLiteral("secret"));
    Done old;
    expired.refresh([&](bool ok, const QString &error, const QJsonArray &) {
        old.called = true;
        old.ok = ok;
        old.error = error;
    });
    QTRY_VERIFY(old.called);
    QVERIFY(!old.ok);
    QCOMPARE(old.error, QStringLiteral("login failed"));
}

void TstTravelItemsRemote::aSecondReadReusesTheSession()
{
    FakeArtworkTransport fake;
    script(fake, QStringLiteral("POST"), kAuthPath, 200,
           authBody(tokenExpiringAt(QDateTime::currentDateTimeUtc().addDays(1))));
    script(fake, QStringLiteral("GET"), kRecordsPath, 200,
           QByteArrayLiteral("{\"items\":[]}"));
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    AssetLoginPool pool;
    remote.setLoginPool(&pool);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    remote.setIdentity(QStringLiteral("ada@trip.test"), QStringLiteral("secret"));
    remote.setScopeId(QStringLiteral("  scope-1  "));
    Done first;
    remote.refresh([&](bool ok, const QString &, const QJsonArray &) {
        first.called = true;
        first.ok = ok;
    });
    QTRY_VERIFY(first.called);
    QVERIFY(first.ok);
    Done second;
    remote.refresh([&](bool ok, const QString &, const QJsonArray &) {
        second.called = true;
        second.ok = ok;
    });
    QTRY_VERIFY(second.called);
    QVERIFY(second.ok);
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kRecordsPath), 2);
    QVERIFY(!fake.calls().constLast().bearer.isEmpty());
}

void TstTravelItemsRemote::aFailedLoginSettlesEveryWaiter()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    script(fake, QStringLiteral("POST"), kAuthPath, 0, QByteArray(), QString());
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    AssetLoginPool pool;
    remote.setLoginPool(&pool);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    remote.setIdentity(QStringLiteral("ada@trip.test"), QStringLiteral("secret"));
    Done leader;
    Done waiter;
    remote.refresh([&](bool ok, const QString &error, const QJsonArray &) {
        leader.called = true;
        leader.ok = ok;
        leader.error = error;
    });
    remote.refresh([&](bool ok, const QString &error, const QJsonArray &) {
        waiter.called = true;
        waiter.ok = ok;
        waiter.error = error;
    });
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    fake.deliverAll();
    QVERIFY(leader.called);
    QVERIFY(waiter.called);
    QVERIFY(!leader.ok);
    QVERIFY(!waiter.ok);
    QCOMPARE(leader.error, QStringLiteral("login failed"));
    QCOMPARE(waiter.error, QStringLiteral("login failed"));
}

void TstTravelItemsRemote::anHttpErrorWithoutABodyNamesTheStatus()
{
    FakeArtworkTransport fake;
    script(fake, QStringLiteral("GET"), kRecordsPath, 500, QByteArray());
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    Done done;
    remote.refresh([&](bool ok, const QString &error, const QJsonArray &) {
        done.called = true;
        done.ok = ok;
        done.error = error;
    });
    QTRY_VERIFY(done.called);
    QVERIFY(!done.ok);
    QCOMPARE(done.error, QStringLiteral("HTTP 500"));
}

void TstTravelItemsRemote::aListThatIsNotAnObjectIsInvalid()
{
    FakeArtworkTransport fake;
    script(fake, QStringLiteral("GET"), QStringLiteral("/custom/records"), 200,
           QByteArrayLiteral("[]"));
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    remote.setRecordsUrlOverride(QStringLiteral("  http://127.0.0.1/custom/records  "));
    Done done;
    remote.refresh([&](bool ok, const QString &error, const QJsonArray &) {
        done.called = true;
        done.ok = ok;
        done.error = error;
    });
    QTRY_VERIFY(done.called);
    QVERIFY(!done.ok);
    QCOMPARE(done.error, QStringLiteral("invalid JSON payload"));
    QCOMPARE(fake.calls().constLast().url.path(), QStringLiteral("/custom/records"));
}

void TstTravelItemsRemote::aCreateAsksTheIdentityScope()
{
    FakeArtworkTransport fake;
    script(fake, QStringLiteral("POST"), kRecordsPath, 200, QByteArrayLiteral("{}"));
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    QString asked;
    remote.setIdentityScope([&](const QString &date) {
        asked = date;
        return QStringLiteral("scope-day");
    });
    QJsonObject body;
    body.insert(QStringLiteral("date"), QStringLiteral("2026-09-26"));
    Done done;
    remote.push(body, QStringLiteral("new-id"), true, [&](bool ok, const QString &error) {
        done.called = true;
        done.ok = ok;
        done.error = error;
    });
    QTRY_VERIFY(done.called);
    QVERIFY(done.ok);
    QCOMPARE(asked, QStringLiteral("2026-09-26"));
    const QJsonObject sent = QJsonDocument::fromJson(fake.calls().constLast().json).object();
    QCOMPARE(sent.value(QStringLiteral("scope")).toString(), QStringLiteral("scope-day"));
    QCOMPARE(sent.value(QStringLiteral("trip")).toString(), QStringLiteral("escape-2026"));
}

void TstTravelItemsRemote::aBlankIdentityScopeDoesNotPost()
{
    FakeArtworkTransport fake;
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    remote.setIdentityScope([](const QString &) { return QStringLiteral("   "); });
    Done done;
    remote.push(QJsonObject(), QStringLiteral("new-id"), true,
                [&](bool ok, const QString &error) {
                    done.called = true;
                    done.ok = ok;
                    done.error = error;
                });
    QVERIFY(done.called);
    QVERIFY(!done.ok);
    QCOMPARE(done.error, QStringLiteral("scope is required"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstTravelItemsRemote::anUpdatePatchesTheRecord()
{
    FakeArtworkTransport fake;
    script(fake, QStringLiteral("PATCH"), kRecordsPath + QStringLiteral("/row-1"), 204,
           QByteArray());
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    remote.setTripId(QStringLiteral(" voyage-2 "));
    QJsonObject body;
    body.insert(QStringLiteral("scope"), QStringLiteral("kept"));
    body.insert(QStringLiteral("title"), QStringLiteral("DL 1"));
    Done done;
    remote.push(body, QStringLiteral("row-1"), false, [&](bool ok, const QString &) {
        done.called = true;
        done.ok = ok;
    });
    QTRY_VERIFY(done.called);
    QVERIFY(done.ok);
    QCOMPARE(fake.count(QStringLiteral("PATCH"), kRecordsPath + QStringLiteral("/row-1")), 1);
    const QJsonObject sent = QJsonDocument::fromJson(fake.calls().constLast().json).object();
    QCOMPARE(sent.value(QStringLiteral("scope")).toString(), QStringLiteral("kept"));
    QCOMPARE(sent.value(QStringLiteral("trip")).toString(), QStringLiteral("voyage-2"));
}

void TstTravelItemsRemote::aDeleteReportsTheStatus()
{
    FakeArtworkTransport fake;
    script(fake, QStringLiteral("DELETE"), kRecordsPath + QStringLiteral("/row-1"), 500,
           QByteArray(), QStringLiteral("gone"));
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    Done failed;
    remote.remove(QStringLiteral("row-1"), [&](bool ok, const QString &error) {
        failed.called = true;
        failed.ok = ok;
        failed.error = error;
    });
    QTRY_VERIFY(failed.called);
    QVERIFY(!failed.ok);
    QCOMPARE(failed.error, QStringLiteral("gone"));

    script(fake, QStringLiteral("DELETE"), kRecordsPath + QStringLiteral("/row-2"), 200,
           QByteArrayLiteral("{}"));
    Done ok;
    remote.remove(QStringLiteral("row-2"), [&](bool good, const QString &) {
        ok.called = true;
        ok.ok = good;
    });
    QTRY_VERIFY(ok.called);
    QVERIFY(ok.ok);
}

void TstTravelItemsRemote::nullContinuationsDoNotCrash()
{
    FakeArtworkTransport fake;
    script(fake, QStringLiteral("GET"), kRecordsPath, 200,
           QByteArrayLiteral("{\"items\":[]}"));
    script(fake, QStringLiteral("POST"), kRecordsPath, 500, QByteArray());
    script(fake, QStringLiteral("DELETE"), kRecordsPath + QStringLiteral("/row-1"), 200,
           QByteArrayLiteral("{}"));
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    remote.setScopeId(QStringLiteral("scope-1"));
    remote.refresh(nullptr);
    remote.push(QJsonObject(), QStringLiteral("new-id"), true, nullptr);
    remote.remove(QStringLiteral("row-1"), nullptr);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kRecordsPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kRecordsPath), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("DELETE"), kRecordsPath + QStringLiteral("/row-1")), 1);
}

void TstTravelItemsRemote::aBlankTripIdLeavesTheConfiguredTrip()
{
    FakeArtworkTransport fake;
    script(fake, QStringLiteral("POST"), kRecordsPath, 200, QByteArrayLiteral("{}"));
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    remote.setScopeId(QStringLiteral("scope-1"));
    remote.setTripId(QStringLiteral("   "));
    Done done;
    remote.push(QJsonObject(), QStringLiteral("new-id"), true, [&](bool ok, const QString &) {
        done.called = true;
        done.ok = ok;
    });
    QTRY_VERIFY(done.called);
    QVERIFY(done.ok);
    const QJsonObject sent = QJsonDocument::fromJson(fake.calls().constLast().json).object();
    QCOMPARE(sent.value(QStringLiteral("trip")).toString(), QStringLiteral("escape-2026"));
}

void TstTravelItemsRemote::aFailedLoginFailsASaveAndADeleteWithoutSendingThem()
{
    FakeArtworkTransport fake;
    script(fake, QStringLiteral("POST"), kAuthPath, 401, QByteArrayLiteral("{}"));
    script(fake, QStringLiteral("POST"), kRecordsPath, 200, QByteArrayLiteral("{}"));
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    AssetLoginPool pool;
    remote.setLoginPool(&pool);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    remote.setIdentity(QStringLiteral("ada@trip.test"), QStringLiteral("secret"));
    remote.setScopeId(QStringLiteral("scope-1"));

    Done saved;
    remote.push(QJsonObject(), QStringLiteral("new-id"), true,
                [&](bool ok, const QString &error) {
                    saved.called = true;
                    saved.ok = ok;
                    saved.error = error;
                });
    QTRY_VERIFY(saved.called);
    QVERIFY(!saved.ok);
    QVERIFY(!saved.error.isEmpty());

    Done removed;
    remote.remove(QStringLiteral("row-1"), [&](bool ok, const QString &error) {
        removed.called = true;
        removed.ok = ok;
        removed.error = error;
    });
    QTRY_VERIFY(removed.called);
    QVERIFY(!removed.ok);
    QVERIFY(!removed.error.isEmpty());

    // Neither write reached the records collection.
    QCOMPARE(fake.count(QStringLiteral("POST"), kRecordsPath), 0);
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kRecordsPath + QStringLiteral("/row-1")), 0);
}

void TstTravelItemsRemote::aRefusedCreateAndAPatchRefusedNameTheirStatus()
{
    FakeArtworkTransport fake;
    script(fake, QStringLiteral("POST"), kRecordsPath, 500, QByteArray());
    script(fake, QStringLiteral("PATCH"), kRecordsPath + QStringLiteral("/row-1"), 400,
           QByteArray());
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    remote.setScopeId(QStringLiteral("scope-1"));

    Done created;
    remote.push(QJsonObject(), QStringLiteral("new-id"), true,
                [&](bool ok, const QString &error) {
                    created.called = true;
                    created.ok = ok;
                    created.error = error;
                });
    QTRY_VERIFY(created.called);
    QVERIFY(!created.ok);
    QCOMPARE(created.error, QStringLiteral("HTTP 500"));

    Done patched;
    remote.push(QJsonObject(), QStringLiteral("row-1"), false,
                [&](bool ok, const QString &error) {
                    patched.called = true;
                    patched.ok = ok;
                    patched.error = error;
                });
    QTRY_VERIFY(patched.called);
    QVERIFY(!patched.ok);
    QCOMPARE(patched.error, QStringLiteral("HTTP 400"));
}

void TstTravelItemsRemote::aFailedLoginWithNoContinuationIsQuiet()
{
    FakeArtworkTransport fake;
    script(fake, QStringLiteral("POST"), kAuthPath, 401, QByteArrayLiteral("{}"));
    TravelItemsRemote remote;
    remote.setTransport(&fake);
    AssetLoginPool pool;
    remote.setLoginPool(&pool);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    remote.setIdentity(QStringLiteral("ada@trip.test"), QStringLiteral("secret"));
    remote.refresh(nullptr);
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    // The login settled with nobody to tell; a later read starts a fresh login.
    QTest::qWait(20);
    Done after;
    remote.refresh([&](bool ok, const QString &error, const QJsonArray &) {
        after.called = true;
        after.ok = ok;
        after.error = error;
    });
    QTRY_VERIFY(after.called);
    QVERIFY(!after.ok);
}


void TstTravelItemsRemote::onboardingJwtBearerFallbackAuthenticatesWithoutPassword()
{
    FakeArtworkTransport fake;
    script(fake, QStringLiteral("GET"), kRecordsPath, 200,
           QByteArrayLiteral("{\"items\":[{\"id\":\"flt1\"}]}"));
    script(fake, QStringLiteral("POST"), kRecordsPath, 200,
           QByteArrayLiteral("{\"id\":\"flt2\"}"));

    TravelItemsRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    remote.setBearerFallback([] { return QStringLiteral("jwt-onboard-bearer"); });
    remote.setIdentityScope([](const QString &) { return QStringLiteral("scope-personal-1"); });
    remote.setTripId(QStringLiteral("trp000000000001"));

    Done refreshed;
    remote.refresh([&](bool ok, const QString &err, const QJsonArray &items) {
        refreshed.called = true;
        refreshed.ok = ok;
        refreshed.error = err;
        refreshed.items = items;
    });
    QTRY_VERIFY(refreshed.called);
    QVERIFY(refreshed.ok);
    QCOMPARE(fake.calls().constLast().bearer, QStringLiteral("jwt-onboard-bearer"));

    Done pushed;
    QJsonObject body;
    body.insert(QStringLiteral("item_type"), QStringLiteral("flight"));
    body.insert(QStringLiteral("date"), QStringLiteral("2026-07-10"));
    body.insert(QStringLiteral("traveler_id"), QStringLiteral("all"));
    remote.push(body, QStringLiteral("flt2"), true, [&](bool ok, const QString &err) {
        pushed.called = true;
        pushed.ok = ok;
        pushed.error = err;
    });
    QTRY_VERIFY(pushed.called);
    QVERIFY2(pushed.ok, qPrintable(pushed.error));
    QCOMPARE(fake.calls().constLast().bearer, QStringLiteral("jwt-onboard-bearer"));
    const QJsonObject sent = QJsonDocument::fromJson(fake.calls().constLast().json).object();
    QCOMPARE(sent.value(QStringLiteral("scope")).toString(), QStringLiteral("scope-personal-1"));
    QCOMPARE(sent.value(QStringLiteral("trip")).toString(), QStringLiteral("trp000000000001"));
}

void TstTravelItemsRemote::deviceHeaderAnd401BearerRefreshPropagateAcrossCrud()
{
    FakeArtworkTransport fake;
    ArtworkReply unauth;
    unauth.status = 401;
    unauth.body = QByteArrayLiteral("{\"message\":\"expired\"}");
    fake.scriptOnce(QStringLiteral("GET"), kRecordsPath, unauth);
    script(fake, QStringLiteral("POST"), QStringLiteral("/api/collections/users/auth-refresh"),
           200, authBody(QStringLiteral("fresh-jwt-bearer")));
    script(fake, QStringLiteral("GET"), kRecordsPath, 200,
           QByteArrayLiteral("{\"items\":[{\"id\":\"flt-ok\"}]}"));

    TravelItemsRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://records.example"));
    remote.setDeviceId(QStringLiteral("dev-travel-42"));
    remote.setBearerFallback([] { return QStringLiteral("stale-jwt-bearer"); });

    Done refreshed;
    remote.refresh([&](bool ok, const QString &err, const QJsonArray &items) {
        refreshed.called = true;
        refreshed.ok = ok;
        refreshed.error = err;
        refreshed.items = items;
    });
    QTRY_VERIFY(refreshed.called);
    QVERIFY2(refreshed.ok, qPrintable(refreshed.error));
    QCOMPARE(refreshed.items.size(), 1);
    QCOMPARE(fake.deviceId(), QStringLiteral("dev-travel-42"));
    QCOMPARE(fake.count(QStringLiteral("POST"),
                        QStringLiteral("/api/collections/users/auth-refresh")), 1);
    QCOMPARE(fake.calls().constLast().bearer, QStringLiteral("fresh-jwt-bearer"));
}

QTEST_MAIN(TstTravelItemsRemote)
#include "tst_travel_items_remote.moc"
