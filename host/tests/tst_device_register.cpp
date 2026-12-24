#include "TpNoModalDialogs.h"

#include "DeviceRegisterChannel.h"
#include "fake/FakeArtworkTransport.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QTest>

namespace {
const QString kRegisterPath = QStringLiteral("/api/tp/register");
const QString kHost = QStringLiteral("http://tp.test");

ArtworkReply answer(int status, const QString &device, const QString &user, const QString &error = QString())
{
    ArtworkReply reply;
    reply.status = status;
    reply.error = error;
    if (status == 200) {
        QJsonObject body;
        body.insert(QStringLiteral("device"), device);
        body.insert(QStringLiteral("user"), user);
        reply.body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    } else {
        QJsonObject body;
        body.insert(QStringLiteral("message"), error);
        reply.body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    }
    return reply;
}
} // namespace

class TstDeviceRegister : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void successfulRegistration();
    void successfulRegistrationWithTokenAndHomeScope();
    void rejectionOnMissingOrInvalidCode();
    void rejectionOnAlreadyRedeemedCode();
    void inFlightRequestSkipping();
    void emptyCodeDoesNotReadEnvironment();
    void testEdgeCases();
    void registrationSendsTravelerNameAndServerOverride();
};

void TstDeviceRegister::initTestCase()
{
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlanner"));
    QCoreApplication::setApplicationName(QStringLiteral("TripPlanner"));
}

void TstDeviceRegister::init()
{
    QSettings settings;
    settings.remove(QStringLiteral("tp_device_id"));
    settings.remove(QStringLiteral("tp_user_id"));
    settings.sync();
    qputenv("TP_INVITE_CODE", "");
}

void TstDeviceRegister::cleanup()
{
    QSettings settings;
    settings.remove(QStringLiteral("tp_device_id"));
    settings.remove(QStringLiteral("tp_user_id"));
    settings.sync();
    qputenv("TP_INVITE_CODE", "");
}

void TstDeviceRegister::successfulRegistration()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"), kRegisterPath,
                answer(200, QStringLiteral("device-1"), QStringLiteral("user-1")));

    bool called = false;
    Registration got;
    QString error;
    DeviceRegisterChannel channel(fake);
    channel.setBaseUrl(kHost);

    channel.registerDevice(QStringLiteral("abcd"), QStringLiteral("My Phone"), QStringLiteral("Android"),
                           [&](const Registration &registration, const QString &err) {
                               called = true;
                               got = registration;
                               error = err;
                           });

    QCOMPARE(fake.count(QStringLiteral("POST"), kRegisterPath), 1);
    QTRY_VERIFY(called);
    QVERIFY(error.isEmpty());
    QCOMPARE(got.deviceId, QStringLiteral("device-1"));
    QCOMPARE(got.userId, QStringLiteral("user-1"));
    QVERIFY(channel.lastError().isEmpty());

    QSettings settings;
    QVERIFY(settings.value(QStringLiteral("tp_device_id")).toString().isEmpty());
    QVERIFY(settings.value(QStringLiteral("tp_user_id")).toString().isEmpty());
}

void TstDeviceRegister::rejectionOnMissingOrInvalidCode()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"), kRegisterPath,
                answer(400, QString(), QString(), QStringLiteral("invalid code")));

    DeviceRegisterChannel channel(fake);
    channel.setBaseUrl(kHost);

    channel.registerDevice(QStringLiteral("bad"), QString(), QString());

    QCOMPARE(fake.count(QStringLiteral("POST"), kRegisterPath), 1);
    QTRY_VERIFY(!channel.lastError().isEmpty());
    QCOMPARE(channel.lastError(), QStringLiteral("invalid code"));

    QSettings settings;
    QVERIFY(settings.value(QStringLiteral("tp_device_id")).toString().isEmpty());
}

void TstDeviceRegister::rejectionOnAlreadyRedeemedCode()
{
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"), kRegisterPath,
                answer(400, QString(), QString(), QStringLiteral("code already redeemed")));

    DeviceRegisterChannel channel(fake);
    channel.setBaseUrl(kHost);

    channel.registerDevice(QStringLiteral("used"), QString(), QString());

    QTRY_VERIFY(!channel.lastError().isEmpty());
    QCOMPARE(channel.lastError(), QStringLiteral("code already redeemed"));
}

void TstDeviceRegister::inFlightRequestSkipping()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    fake.script(QStringLiteral("POST"), kRegisterPath,
                answer(200, QStringLiteral("device-1"), QStringLiteral("user-1")));

    DeviceRegisterChannel channel(fake);
    channel.setBaseUrl(kHost);

    channel.registerDevice(QStringLiteral("code1"), QString(), QString());
    channel.registerDevice(QStringLiteral("code2"), QString(), QString());

    QCOMPARE(fake.count(QStringLiteral("POST"), kRegisterPath), 1);
    QVERIFY(channel.inFlight());

    fake.deliverAll();
    QTRY_VERIFY(!channel.inFlight());
}

void TstDeviceRegister::emptyCodeDoesNotReadEnvironment()
{
    qputenv("TP_INVITE_CODE", "env-code");
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"), kRegisterPath,
                answer(200, QStringLiteral("device-2"), QStringLiteral("user-2")));

    DeviceRegisterChannel channel(fake);
    channel.setBaseUrl(kHost);

    QString error;
    channel.registerDevice(QString(), QString(), QString(),
                           [&](const Registration &, const QString &err) { error = err; });

    QCOMPARE(fake.count(QStringLiteral("POST"), kRegisterPath), 0);
    QCOMPARE(error, QStringLiteral("no invite code provided"));
}

void TstDeviceRegister::testEdgeCases()
{
    FakeArtworkTransport fake;
    DeviceRegisterChannel channel(fake);

    // 1. Missing baseUrl
    channel.registerDevice(QStringLiteral("code"), QString(), QString());
    QCOMPARE(channel.lastError(), QStringLiteral("no server address"));

    channel.setBaseUrl(kHost);

    // 2. Empty code and empty env var
    qputenv("TP_INVITE_CODE", "");
    channel.registerDevice(QStringLiteral("  "), QString(), QString());
    QCOMPARE(channel.lastError(), QStringLiteral("no invite code provided"));

    // 3. Error without reply.error string (tests "the server answered %1")
    ArtworkReply reply500;
    reply500.status = 500;
    reply500.error = QString();
    fake.script(QStringLiteral("POST"), kRegisterPath, reply500);

    channel.registerDevice(QStringLiteral("validcode"), QString(), QString());
    QTRY_COMPARE(channel.lastError(), QStringLiteral("the server answered 500"));
    QTRY_VERIFY(!channel.inFlight());

    // 4. Invalid response format (missing device/user)
    ArtworkReply reply200BadJson;
    reply200BadJson.status = 200;
    reply200BadJson.body = "{\"something_else\":\"val\"}";
    fake.script(QStringLiteral("POST"), kRegisterPath, reply200BadJson);

    channel.registerDevice(QStringLiteral("validcode2"), QString(), QString());
    QTRY_COMPARE(channel.lastError(), QStringLiteral("invalid response format"));
}


void TstDeviceRegister::successfulRegistrationWithTokenAndHomeScope()
{
    FakeArtworkTransport fake;
    ArtworkReply reply;
    reply.status = 200;
    QJsonObject body;
    body.insert(QStringLiteral("device"), QStringLiteral("device-jwt"));
    body.insert(QStringLiteral("user"), QStringLiteral("user-jwt"));
    body.insert(QStringLiteral("home_scope"), QStringLiteral("scope-personal"));
    body.insert(QStringLiteral("token"), QStringLiteral("jwt.token.value"));
    reply.body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    fake.script(QStringLiteral("POST"), kRegisterPath, reply);

    bool called = false;
    Registration got;
    DeviceRegisterChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.registerDevice(QStringLiteral("abcd-efgh-ijkl-mnop"), QStringLiteral("Pixel"),
                           QStringLiteral("android"),
                           [&](const Registration &registration, const QString &err) {
                               called = true;
                               got = registration;
                               QVERIFY(err.isEmpty());
                           });
    QTRY_VERIFY(called);
    QCOMPARE(got.deviceId, QStringLiteral("device-jwt"));
    QCOMPARE(got.userId, QStringLiteral("user-jwt"));
    QCOMPARE(got.homeScopeId, QStringLiteral("scope-personal"));
    QCOMPARE(got.token, QStringLiteral("jwt.token.value"));
}

void TstDeviceRegister::registrationSendsTravelerNameAndServerOverride()
{
    FakeArtworkTransport fake;
    ArtworkReply reply;
    reply.status = 200;
    QJsonObject body;
    body.insert(QStringLiteral("device"), QStringLiteral("dev-override"));
    body.insert(QStringLiteral("user"), QStringLiteral("usr-override"));
    body.insert(QStringLiteral("home_scope"), QStringLiteral("scp-override"));
    body.insert(QStringLiteral("token"), QStringLiteral("jwt-override"));
    reply.body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    fake.script(QStringLiteral("POST"), kRegisterPath, reply);

    DeviceRegisterChannel channel(fake);
    channel.setBaseUrl(kHost);

    bool finished = false;
    Registration reg;
    channel.registerDevice(QStringLiteral("  Jill  "),
                           QStringLiteral("river-nacho-gulp-plywood"),
                           QStringLiteral("Jill Phone"),
                           QStringLiteral("android"),
                           QStringLiteral("https://override.tp.test/"),
                           [&](const Registration &got, const QString &err) {
                               finished = true;
                               reg = got;
                               QVERIFY(err.isEmpty());
                           });
    QTRY_VERIFY(finished);
    QCOMPARE(channel.baseUrl(), kHost);
    QCOMPARE(fake.calls().size(), 1);
    const ArtworkCall &call = fake.calls().at(0);
    QCOMPARE(call.url.toString(), QStringLiteral("https://override.tp.test/api/tp/register"));
    const QJsonObject sent = QJsonDocument::fromJson(call.json).object();
    QCOMPARE(sent.value(QStringLiteral("name")).toString(), QStringLiteral("Jill"));
    QCOMPARE(sent.value(QStringLiteral("code")).toString(), QStringLiteral("river-nacho-gulp-plywood"));
    QCOMPARE(reg.displayName, QStringLiteral("Jill"));
    QCOMPARE(reg.token, QStringLiteral("jwt-override"));
}

QTEST_MAIN(TstDeviceRegister)
#include "tst_device_register.moc"
