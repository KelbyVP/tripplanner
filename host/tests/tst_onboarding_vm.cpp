#include "TpNoModalDialogs.h"

#include "OnboardingViewModel.h"
#include "OnboardingService.h"
#include "DeviceRegisterChannel.h"
#include "ProductionEndpoints.h"
#include "TokenProtection.h"
#include "fake/FakeArtworkTransport.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QSignalSpy>
#include <QTest>

namespace {
const QString kRegisterPath = QStringLiteral("/api/tp/register");
const QString kHost = QStringLiteral("http://tp.test");

ArtworkReply answer(int status, const QString &device, const QString &user,
                    const QString &error = QString())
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

TokenCodec wrappingCodec(bool failProtect = false)
{
    auto protect = [failProtect](const QString &plain, QString *out, QString *error) {
        if (failProtect) {
            if (error)
                *error = QStringLiteral("DPAPI protect failed");
            return false;
        }
        if (out)
            *out = QStringLiteral("wrap:")
                + QString::fromLatin1(plain.toUtf8().toBase64());
        return true;
    };
    auto unprotect = [](const QString &stored, QString *out, QString *error) {
        const QString payload = stored.mid(5);
        const QByteArray raw = QByteArray::fromBase64(
            payload.toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
        if (raw.isEmpty() && !payload.isEmpty()) {
            if (error)
                *error = QStringLiteral("DPAPI unprotect failed");
            return false;
        }
        if (out)
            *out = QString::fromUtf8(raw);
        return true;
    };
    return TokenCodec(QStringLiteral("wrap:"), protect, unprotect);
}

struct OnboardingRig
{
    FakeArtworkTransport fake;
    DeviceRegisterChannel channel;
    OnboardingService service;
    OnboardingViewModel vm;

    explicit OnboardingRig(bool withHost = true)
        : channel(fake)
        , service(channel)
        , vm(service)
    {
        if (withHost)
            channel.setBaseUrl(kHost);
    }
};

} // namespace

class TstOnboardingVm : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void testInitialUnboardedState();
    void testPreExistingCredentials();
    void testCodeNormalization();
    void testSuccessfulRedemption();
    void testErrorTransformations();
    void testHeadlessBootstrap();
    void testInFlightGuardPreventsRetries();
    void testInviteFromArguments();
    void testSelectTravelerDirect();
    void testAvailableTravelers();
    void testRetryAfterFailure();
    void testEmptyCodeShowsValidation();
    void testDeviceLabelSetter();
    void testUnknownTravelerSelect();
    void anIdleWatchSettlesImmediately();
    void pollWhileTheChannelIsBusyDoesNothing();
    void testPersistsTokenAndHomeScope();
    void testEffectiveServerUrlPrecedenceAndTokenProtection();
    void testStep2BackupOfferAndUniqueOfflineSampleUuid();
    void testMintInviteListDevicesAndRevokeDevice();
    void testInjectedCodecWrapsAuthTokenRoundTrip();
    void testFailedTokenSealFailsClosedWithoutPlaintext();
    void testRedeemReportsTokenStorageFailureAndKeepsSettingsClean();
};

void TstOnboardingVm::initTestCase()
{
    QCoreApplication::setOrganizationName(QStringLiteral("TripPlanner"));
    QCoreApplication::setApplicationName(QStringLiteral("TripPlanner"));
    qputenv("TP_INVITE_CODE", "");
    qputenv("TP_DEVICE_LABEL", "");
}

void TstOnboardingVm::init()
{
    QSettings settings;
    settings.remove(QStringLiteral("tp_device_id"));
    settings.remove(QStringLiteral("tp_user_id"));
    settings.remove(QStringLiteral("tp_home_scope_id"));
    settings.remove(QStringLiteral("tp_auth_token"));
    settings.remove(QStringLiteral("tp_server_url"));
    settings.remove(QStringLiteral("tp_backup_decision"));
    settings.remove(QStringLiteral("display_name"));
    settings.remove(QStringLiteral("tp_traveler_key"));
    settings.sync();
    qputenv("TP_INVITE_CODE", "");
}

void TstOnboardingVm::cleanup()
{
    QSettings settings;
    settings.remove(QStringLiteral("tp_device_id"));
    settings.remove(QStringLiteral("tp_user_id"));
    settings.remove(QStringLiteral("tp_home_scope_id"));
    settings.remove(QStringLiteral("tp_auth_token"));
    settings.remove(QStringLiteral("tp_server_url"));
    settings.remove(QStringLiteral("tp_backup_decision"));
    settings.remove(QStringLiteral("display_name"));
    settings.remove(QStringLiteral("tp_traveler_key"));
    settings.sync();
    qputenv("TP_INVITE_CODE", "");
}

void TstOnboardingVm::testInitialUnboardedState()
{
    OnboardingRig rig;
    OnboardingViewModel &vm = rig.vm;

    QVERIFY(!vm.isOnboarded());
    QVERIFY(!vm.inFlight());
    QVERIFY(vm.errorMessage().isEmpty());
}

void TstOnboardingVm::testPreExistingCredentials()
{
    QSettings settings;
    settings.setValue(QStringLiteral("tp_device_id"), QStringLiteral("device-1"));
    settings.setValue(QStringLiteral("tp_user_id"), QStringLiteral("user-1"));
    settings.sync();

    OnboardingRig rig;
    QVERIFY(rig.vm.isOnboarded());
}

void TstOnboardingVm::testCodeNormalization()
{
    OnboardingRig rig;
    OnboardingViewModel &vm = rig.vm;

    QCOMPARE(vm.normalizeCode(QStringLiteral("  River  Nacho Gulp Plywood ")),
             QStringLiteral("river-nacho-gulp-plywood"));
    QCOMPARE(vm.normalizeCode(QStringLiteral("River,Nacho,Gulp,Plywood")),
             QStringLiteral("river-nacho-gulp-plywood"));
    QCOMPARE(vm.normalizeCode(QStringLiteral("river.nacho.gulp.plywood")),
             QStringLiteral("river-nacho-gulp-plywood"));
    QCOMPARE(vm.normalizeCode(QStringLiteral("river · nacho · gulp · plywood")),
             QStringLiteral("river-nacho-gulp-plywood"));
    QCOMPARE(vm.normalizeCode(QStringLiteral("\"river\" 'nacho' (gulp) [plywood]")),
             QStringLiteral("river-nacho-gulp-plywood"));
    QCOMPARE(vm.normalizeCode(QStringLiteral("river-")),
             QStringLiteral("river"));
    QCOMPARE(vm.normalizeCode(QStringLiteral("river -")),
             QStringLiteral("river"));
}

void TstOnboardingVm::testSuccessfulRedemption()
{
    OnboardingRig rig;
    rig.fake.script(QStringLiteral("POST"), kRegisterPath,
                    answer(200, QStringLiteral("device-1"), QStringLiteral("user-1")));
    OnboardingViewModel &vm = rig.vm;

    bool succeeded = false;
    QObject::connect(&vm, &OnboardingViewModel::registrationSucceeded,
                     [&succeeded] { succeeded = true; });

    vm.redeemCode(QStringLiteral(" river  nacho gulp plywood "));

    const ArtworkCall call = rig.fake.calls().at(0);
    const QJsonObject body = QJsonDocument::fromJson(call.json).object();
    QCOMPARE(body.value(QStringLiteral("code")).toString(),
             QStringLiteral("river-nacho-gulp-plywood"));
    const QString platform = body.value(QStringLiteral("platform")).toString();
    QVERIFY(platform == QStringLiteral("android")
            || platform == QStringLiteral("desktop")
            || platform == QStringLiteral("other"));

    QTRY_VERIFY(succeeded);
    QVERIFY(vm.isOnboarded());
    QVERIFY(!vm.inFlight());
    QVERIFY(vm.errorMessage().isEmpty());

    QSettings settings;
    QCOMPARE(settings.value(QStringLiteral("tp_device_id")).toString(), QStringLiteral("device-1"));
    QCOMPARE(settings.value(QStringLiteral("tp_user_id")).toString(), QStringLiteral("user-1"));
}

void TstOnboardingVm::testErrorTransformations()
{
    OnboardingRig rig;
    OnboardingViewModel &vm = rig.vm;

    // Unknown code -> "We do not know that code. Check each word."
    rig.fake.script(QStringLiteral("POST"), kRegisterPath,
                answer(400, QString(), QString(), QStringLiteral("no invite carries that code")));
    vm.redeemCode(QStringLiteral("unknown-code-here"));
    QTRY_COMPARE(vm.errorMessage(),
                 QStringLiteral("We do not know that code. Check each word."));
    QVERIFY(!vm.inFlight());

    rig.fake.script(QStringLiteral("POST"), kRegisterPath,
                    answer(400, QString(), QString(), QStringLiteral("no invite code provided")));
    vm.redeemCode(QStringLiteral("short"));
    QTRY_COMPARE(vm.errorMessage(),
                 QStringLiteral("Enter all 4 words of your invite code."));

    rig.fake.script(QStringLiteral("POST"), kRegisterPath,
                    answer(400, QString(), QString(), QStringLiteral("code used, sorry")));
    vm.redeemCode(QStringLiteral("word used comma"));
    QTRY_COMPARE(vm.errorMessage(),
                 QStringLiteral("That code was already used."));

    // Already redeemed -> "That code was already used."
    rig.fake.script(QStringLiteral("POST"), kRegisterPath,
                    answer(400, QString(), QString(), QStringLiteral("already been redeemed")));
    vm.redeemCode(QStringLiteral("used-code-four"));
    QTRY_COMPARE(vm.errorMessage(),
                 QStringLiteral("That code was already used."));
    QVERIFY(!vm.inFlight());

    // Offline / connection -> "No connection. Check Wi-Fi or cellular."
    ArtworkReply offline;
    offline.status = 0;
    offline.error = QStringLiteral("connection refused");
    rig.fake.script(QStringLiteral("POST"), kRegisterPath, offline);
    vm.redeemCode(QStringLiteral("offline-here-four"));
    QTRY_COMPARE(vm.errorMessage(),
                 QStringLiteral("No connection. Check Wi-Fi or cellular."));
    QVERIFY(!vm.inFlight());
}

void TstOnboardingVm::anIdleWatchSettlesImmediately()
{
    OnboardingRig rig(false);
    OnboardingViewModel &vm = rig.vm;
    vm.redeemCode(QStringLiteral("no-host-four"));
    QVERIFY(!vm.inFlight());
    QVERIFY(!vm.errorMessage().isEmpty());
}

void TstOnboardingVm::pollWhileTheChannelIsBusyDoesNothing()
{
    OnboardingRig rig;
    rig.fake.setAutoDeliver(false);
    OnboardingViewModel &vm = rig.vm;
    vm.redeemCode(QStringLiteral("first-code-one-two"));
    QVERIFY(vm.inFlight());
    QVERIFY(rig.channel.inFlight());
    QTest::qWait(40);
    QVERIFY(rig.channel.inFlight());
    QVERIFY(vm.inFlight());
}

void TstOnboardingVm::testHeadlessBootstrap()
{
    qputenv("TP_INVITE_CODE", "env-code-four");

    OnboardingRig rig;
    rig.fake.script(QStringLiteral("POST"), kRegisterPath,
                    answer(200, QStringLiteral("device-3"), QStringLiteral("user-3")));
    OnboardingViewModel &vm = rig.vm;

    // Env var path with an empty CLI code.
    QVERIFY(vm.processHeadlessBootstrap(QString()));
    const ArtworkCall call = rig.fake.calls().at(0);
    const QJsonObject body = QJsonDocument::fromJson(call.json).object();
    QCOMPARE(body.value(QStringLiteral("code")).toString(), QStringLiteral("env-code-four"));
    QTRY_VERIFY(vm.isOnboarded());

    // Prefer the explicitly passed CLI code over the environment.
    OnboardingRig rig2;
    rig2.fake.script(QStringLiteral("POST"), kRegisterPath,
                     answer(200, QStringLiteral("device-4"), QStringLiteral("user-4")));
    QVERIFY(rig2.vm.processHeadlessBootstrap(QStringLiteral("cli-code-four")));
    QTRY_VERIFY(rig2.vm.isOnboarded());

    // No code anywhere -> false.
    qputenv("TP_INVITE_CODE", "");
    OnboardingViewModel vm3(rig2.service);
    QVERIFY(!vm3.processHeadlessBootstrap(QStringLiteral("  ")));
}

void TstOnboardingVm::testInFlightGuardPreventsRetries()
{
    OnboardingRig rig;
    rig.fake.setAutoDeliver(false);
    OnboardingViewModel &vm = rig.vm;

    vm.redeemCode(QStringLiteral("first-code-one-two"));
    QVERIFY(vm.inFlight());

    // Attempting a second redemption or retry while in-flight must be safely ignored
    vm.redeemCode(QStringLiteral("second-code-three-four"));
    // The underlying channel only has the first call queued
    QCOMPARE(rig.fake.calls().size(), 1);
    const ArtworkCall call = rig.fake.calls().at(0);
    const QJsonObject body = QJsonDocument::fromJson(call.json).object();
    QCOMPARE(body.value(QStringLiteral("code")).toString(), QStringLiteral("first-code-one-two"));
}

void TstOnboardingVm::testInviteFromArguments()
{
    // Normal flag followed by code
    QStringList args1 = { QStringLiteral("app.exe"), QStringLiteral("--invite"), QStringLiteral("word-word-word-word") };
    QCOMPARE(OnboardingViewModel::inviteFromArguments(args1), QStringLiteral("word-word-word-word"));

    // Trailing --invite flag with no following argument
    QStringList args2 = { QStringLiteral("app.exe"), QStringLiteral("--invite") };
    QVERIFY(OnboardingViewModel::inviteFromArguments(args2).isEmpty());

    // Flag with empty string
    QStringList args3 = { QStringLiteral("app.exe"), QStringLiteral("--invite"), QStringLiteral("   ") };
    QVERIFY(OnboardingViewModel::inviteFromArguments(args3).isEmpty());

    // No --invite flag present
    QStringList args4 = { QStringLiteral("app.exe"), QStringLiteral("--fullscreen") };
    QVERIFY(OnboardingViewModel::inviteFromArguments(args4).isEmpty());
}

void TstOnboardingVm::testSelectTravelerDirect()
{
    OnboardingRig rig;
    OnboardingViewModel &vm = rig.vm;

    QVERIFY(!vm.isOnboarded());

    QSignalSpy successSpy(&vm, &OnboardingViewModel::registrationSucceeded);
    QSignalSpy onboardedSpy(&vm, &OnboardingViewModel::isOnboardedChanged);

    vm.selectTraveler(QStringLiteral("kelby"));

    QVERIFY(vm.isOnboarded());
    QCOMPARE(successSpy.count(), 1);
    QCOMPARE(onboardedSpy.count(), 1);
    QCOMPARE(vm.currentTraveler(), QStringLiteral("Kelby"));
    QCOMPARE(vm.currentTravelerId(), QStringLiteral("kelby"));

    QSettings settings;
    QCOMPARE(settings.value(QStringLiteral("tp_user_id")).toString(), QStringLiteral("usr_kelby"));
    QCOMPARE(settings.value(QStringLiteral("tp_device_id")).toString(), QStringLiteral("dev_kelby_phone"));
    QCOMPARE(settings.value(QStringLiteral("tp_traveler_key")).toString(), QStringLiteral("kelby"));
    QCOMPARE(settings.value(QStringLiteral("display_name")).toString(), QStringLiteral("Kelby"));

    // Select Jill
    vm.selectTraveler(QStringLiteral("jill"));
    QCOMPARE(vm.currentTraveler(), QStringLiteral("Jill"));
    QCOMPARE(vm.currentTravelerId(), QStringLiteral("jill"));
    QCOMPARE(settings.value(QStringLiteral("tp_user_id")).toString(), QStringLiteral("usr_jill"));

    // Select Clint
    vm.selectTraveler(QStringLiteral("clint"));
    QCOMPARE(vm.currentTraveler(), QStringLiteral("Clint"));
    QCOMPARE(vm.currentTravelerId(), QStringLiteral("clint"));
    QCOMPARE(settings.value(QStringLiteral("tp_user_id")).toString(), QStringLiteral("usr_clint"));

    // Select Dawnell
    vm.selectTraveler(QStringLiteral("dawnell"));
    QCOMPARE(vm.currentTraveler(), QStringLiteral("Dawnell"));
    QCOMPARE(vm.currentTravelerId(), QStringLiteral("dawnell"));
    QCOMPARE(settings.value(QStringLiteral("tp_user_id")).toString(), QStringLiteral("usr_dawnell"));
}

void TstOnboardingVm::testAvailableTravelers()
{
    OnboardingRig rig;
    const QVariantList list = rig.vm.availableTravelers();
    QCOMPARE(list.size(), 4);

    QStringList keys;
    for (const QVariant &item : list) {
        keys.append(item.toMap().value(QStringLiteral("key")).toString());
    }
    QVERIFY(keys.contains(QStringLiteral("kelby")));
    QVERIFY(keys.contains(QStringLiteral("jill")));
    QVERIFY(keys.contains(QStringLiteral("clint")));
    QVERIFY(keys.contains(QStringLiteral("dawnell")));
}

void TstOnboardingVm::testRetryAfterFailure()
{
    OnboardingRig rig;
    rig.fake.script(QStringLiteral("POST"), kRegisterPath,
                    answer(400, QString(), QString(), QStringLiteral("no invite carries that code")));
    OnboardingViewModel &vm = rig.vm;

    vm.redeemCode(QStringLiteral("bad-code-here-four"));
    QTRY_COMPARE(vm.errorMessage(),
                 QStringLiteral("We do not know that code. Check each word."));

    rig.fake.script(QStringLiteral("POST"), kRegisterPath,
                    answer(200, QStringLiteral("device-retry"), QStringLiteral("user-retry")));
    vm.retry();
    QTRY_VERIFY(vm.isOnboarded());
}

void TstOnboardingVm::testEmptyCodeShowsValidation()
{
    OnboardingRig rig;
    OnboardingViewModel &vm = rig.vm;

    vm.redeemCode(QStringLiteral("   "));
    QCOMPARE(vm.errorMessage(), QStringLiteral("Enter all 4 words of your invite code."));
    QVERIFY(!vm.inFlight());
}

void TstOnboardingVm::testDeviceLabelSetter()
{
    OnboardingRig rig;
    OnboardingViewModel &vm = rig.vm;

    QSignalSpy spy(&vm, &OnboardingViewModel::deviceLabelChanged);
    vm.setDeviceLabel(QStringLiteral("Kelby phone"));
    QCOMPARE(vm.deviceLabel(), QStringLiteral("Kelby phone"));
    QCOMPARE(spy.count(), 1);
    vm.setDeviceLabel(QStringLiteral("Kelby phone"));
    QCOMPARE(spy.count(), 1);
}

void TstOnboardingVm::testUnknownTravelerSelect()
{
    OnboardingRig rig;
    OnboardingViewModel &vm = rig.vm;

    vm.selectTraveler(QStringLiteral("guest"));
    QCOMPARE(vm.currentTraveler(), QStringLiteral("guest"));
    QCOMPARE(vm.currentTravelerId(), QStringLiteral("guest"));
    QSettings settings;
    QCOMPARE(settings.value(QStringLiteral("tp_traveler_key")).toString(), QStringLiteral("guest"));
    QCOMPARE(settings.value(QStringLiteral("tp_device_model")).toString(), QStringLiteral("Android Phone"));
}


void TstOnboardingVm::testPersistsTokenAndHomeScope()
{
    OnboardingRig rig;
    ArtworkReply reply;
    reply.status = 200;
    QJsonObject body;
    body.insert(QStringLiteral("device"), QStringLiteral("dev-99"));
    body.insert(QStringLiteral("user"), QStringLiteral("usr-99"));
    body.insert(QStringLiteral("home_scope"), QStringLiteral("scope-99"));
    body.insert(QStringLiteral("token"), QStringLiteral("pb-jwt-99"));
    reply.body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    rig.fake.script(QStringLiteral("POST"), kRegisterPath, reply);

    rig.vm.redeemCode(QStringLiteral("river nacho gulp plywood"));
    QTRY_VERIFY(rig.vm.isOnboarded());
    QCOMPARE(rig.service.deviceId(), QStringLiteral("dev-99"));
    QCOMPARE(rig.service.userId(), QStringLiteral("usr-99"));
    QCOMPARE(rig.service.homeScopeId(), QStringLiteral("scope-99"));
    QCOMPARE(rig.service.authToken(), QStringLiteral("pb-jwt-99"));

    rig.service.clearCredentials();
    QVERIFY(!rig.service.hasCredentials());
    QVERIFY(rig.service.authToken().isEmpty());
    QVERIFY(rig.service.homeScopeId().isEmpty());
}

void TstOnboardingVm::testEffectiveServerUrlPrecedenceAndTokenProtection()
{
    OnboardingRig rig(false);
    QVERIFY(!rig.service.hasExplicitServerUrl());
    QVERIFY(!rig.service.hasToken());
    QCOMPARE(rig.service.effectiveServerUrl(), QString::fromLatin1(kDefaultServerUrl));
    QCOMPARE(rig.service.effectiveServerUrl(QStringLiteral("https://env.tp.test/")),
             QStringLiteral("https://env.tp.test"));

    rig.service.setServerUrl(QStringLiteral("https://persisted.tp.test/"));
    QVERIFY(rig.service.hasExplicitServerUrl());
    QCOMPARE(rig.service.effectiveServerUrl(), QStringLiteral("https://persisted.tp.test"));
    QCOMPARE(rig.service.effectiveServerUrl(QStringLiteral("https://env.tp.test")),
             QStringLiteral("https://env.tp.test"));

    rig.service.updateAuthToken(QStringLiteral("secret-jwt-token"));
    QVERIFY(rig.service.hasToken());
    QCOMPARE(rig.service.authToken(), QStringLiteral("secret-jwt-token"));
    QCOMPARE(OnboardingService::storedAuthToken(), QStringLiteral("secret-jwt-token"));
#ifdef Q_OS_WIN
    QSettings rawSettings;
    const QString storedRaw = rawSettings.value(QStringLiteral("tp_auth_token")).toString();
    QVERIFY2(storedRaw.startsWith(QStringLiteral("dpapi:")),
             "Windows auth token must be DPAPI-protected in QSettings");
#endif

    // Legacy plain tokens written by older builds still load transparently.
    QSettings legacy;
    legacy.setValue(QStringLiteral("tp_auth_token"), QStringLiteral("legacy-plain-jwt"));
    legacy.sync();
    QCOMPARE(rig.service.authToken(), QStringLiteral("legacy-plain-jwt"));
}

void TstOnboardingVm::testStep2BackupOfferAndUniqueOfflineSampleUuid()
{
    OnboardingRig rig;
    ArtworkReply reply;
    reply.status = 200;
    QJsonObject body;
    body.insert(QStringLiteral("device"), QStringLiteral("dev-step2"));
    body.insert(QStringLiteral("user"), QStringLiteral("usr-step2"));
    body.insert(QStringLiteral("home_scope"), QStringLiteral("scp-step2"));
    body.insert(QStringLiteral("token"), QStringLiteral("jwt-step2"));
    reply.body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    rig.fake.script(QStringLiteral("POST"), kRegisterPath, reply);

    QString declinedScope;
    rig.vm.setDriveBackupActions(
        [](const QString &, std::function<void(bool, const QString &)> done) {
            done(true, QString());
        },
        [&declinedScope](const QString &scopeId) { declinedScope = scopeId; });

    rig.vm.redeemCode(QStringLiteral("Dawnell"),
                      QStringLiteral("River Nacho Gulp Plywood"),
                      QStringLiteral("http://custom.tp.test"));
    QTRY_VERIFY(rig.vm.isOnboarded());
    QVERIFY(rig.vm.needsBackupDecision());
    QCOMPARE(rig.vm.currentTraveler(), QStringLiteral("Dawnell"));

    const QJsonObject sent = QJsonDocument::fromJson(rig.fake.calls().first().json).object();
    QCOMPARE(sent.value(QStringLiteral("name")).toString(), QStringLiteral("Dawnell"));
    QCOMPARE(rig.fake.calls().first().url.toString(),
             QStringLiteral("http://custom.tp.test/api/tp/register"));

    rig.vm.declineGoogleDrive();
    QVERIFY(!rig.vm.needsBackupDecision());
    QCOMPARE(declinedScope, QStringLiteral("scp-step2"));
    QCOMPARE(rig.service.backupDecision(), QStringLiteral("declined"));

    // Secondary offline sample mode mints a unique dev_<uuid>, never colliding dev_kelby_phone.
    OnboardingRig sampleA;
    sampleA.vm.exploreOfflineSampleTrip(QStringLiteral("Alex"));
    const QString devA = sampleA.service.deviceId();
    QVERIFY(sampleA.vm.isOnboarded());
    QVERIFY(!sampleA.vm.needsBackupDecision());
    QVERIFY(devA.startsWith(QStringLiteral("dev_")));
    QVERIFY(devA != QStringLiteral("dev_kelby_phone"));

    rig.service.clearCredentials();
    OnboardingRig sampleB;
    sampleB.vm.exploreOfflineSampleTrip(QStringLiteral("Alex"));
    const QString devB = sampleB.service.deviceId();
    QVERIFY(devB.startsWith(QStringLiteral("dev_")));
    QVERIFY(devA != devB);
}

void TstOnboardingVm::testMintInviteListDevicesAndRevokeDevice()
{
    OnboardingRig rig;
    ArtworkReply regReply;
    regReply.status = 200;
    regReply.body = QByteArrayLiteral(
        "{\"device\":\"dev-owner\",\"user\":\"usr-owner\","
        "\"home_scope\":\"scp-owner\",\"token\":\"jwt-owner\"}");
    rig.fake.script(QStringLiteral("POST"), kRegisterPath, regReply);

    ArtworkReply inviteReply;
    inviteReply.status = 200;
    inviteReply.body = QByteArrayLiteral("{\"code\":\"maple-harbor-lantern-spruce\"}");
    rig.fake.script(QStringLiteral("POST"), QStringLiteral("/api/tp/invite"), inviteReply);

    ArtworkReply listReply;
    listReply.status = 200;
    listReply.body = QByteArrayLiteral(
        "{\"items\":["
        "{\"id\":\"dev-owner\",\"label\":\"Owner PC\",\"platform\":\"desktop\",\"revoked_on\":\"\"},"
        "{\"id\":\"dev-old\",\"label\":\"Old Phone\",\"platform\":\"android\",\"revoked_on\":\"\"}"
        "]}");
    rig.fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/devices/records"),
                    listReply);

    ArtworkReply patchReply;
    patchReply.status = 200;
    patchReply.body = QByteArrayLiteral("{\"id\":\"dev-old\"}");
    rig.fake.script(QStringLiteral("PATCH"),
                    QStringLiteral("/api/collections/devices/records/dev-old"), patchReply);

    ArtworkReply delReply;
    delReply.status = 204;
    rig.fake.script(QStringLiteral("DELETE"),
                    QStringLiteral("/api/collections/devices/records/dev-old"), delReply);

    rig.vm.redeemCode(QStringLiteral("Kelby"), QStringLiteral("river nacho gulp plywood"));
    QTRY_VERIFY(rig.vm.isOnboarded());

    rig.vm.mintInvite(QStringLiteral("Clint"), QString(),
                      QStringList{QStringLiteral("Alaska 2026")}, true);
    QTRY_COMPARE(rig.vm.lastMintedCode(), QStringLiteral("maple-harbor-lantern-spruce"));
    QCOMPARE(rig.vm.lastInviteGrantSummary(),
             QStringLiteral("This code sets up Clint. Clint will see: Alaska 2026. Nothing else."));
    QCOMPARE(rig.fake.deviceId(), QStringLiteral("dev-owner"));

    rig.vm.listDevices();
    QTRY_COMPARE(rig.vm.registeredDevices().size(), 2);

    rig.vm.revokeDevice(QStringLiteral("dev-old"));
    QTRY_COMPARE(rig.vm.registeredDevices().size(), 1);
    QCOMPARE(rig.fake.count(QStringLiteral("PATCH"),
                            QStringLiteral("/api/collections/devices/records/dev-old")), 1);
    QCOMPARE(rig.fake.count(QStringLiteral("DELETE"),
                            QStringLiteral("/api/collections/devices/records/dev-old")), 1);
}


void TstOnboardingVm::testInjectedCodecWrapsAuthTokenRoundTrip()
{
    FakeArtworkTransport fake;
    DeviceRegisterChannel channel(fake);
    const TokenCodec codec = wrappingCodec(false);
    OnboardingService service(channel, codec);

    QString error;
    QVERIFY(service.updateAuthToken(QStringLiteral("secret-jwt-token"), &error));
    QVERIFY(error.isEmpty());

    QSettings raw;
    const QString stored = raw.value(QStringLiteral("tp_auth_token")).toString();
    QVERIFY(stored.startsWith(QStringLiteral("wrap:")));
    QVERIFY(!stored.contains(QStringLiteral("secret-jwt-token")));
    QCOMPARE(service.tokenCodec().prefix(), QStringLiteral("wrap:"));
    QCOMPARE(service.authToken(), QStringLiteral("secret-jwt-token"));

    QString plain;
    QVERIFY(codec.open(stored, &plain));
    QCOMPARE(plain, QStringLiteral("secret-jwt-token"));

    // Legacy plaintext written by older builds still loads transparently.
    QSettings legacy;
    legacy.setValue(QStringLiteral("tp_auth_token"), QStringLiteral("legacy-plain-jwt"));
    legacy.sync();
    QCOMPARE(service.authToken(), QStringLiteral("legacy-plain-jwt"));
}

void TstOnboardingVm::testFailedTokenSealFailsClosedWithoutPlaintext()
{
    FakeArtworkTransport fake;
    DeviceRegisterChannel channel(fake);
    OnboardingService working(channel, wrappingCodec(false));
    QVERIFY(working.updateAuthToken(QStringLiteral("old-token")));

    OnboardingService failing(channel, wrappingCodec(true));
    QString error;
    QVERIFY(!failing.updateAuthToken(QStringLiteral("new-token"), &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(error.contains(QStringLiteral("DPAPI"), Qt::CaseInsensitive));

    QSettings raw;
    const QString stored = raw.value(QStringLiteral("tp_auth_token")).toString();
    QVERIFY(stored.startsWith(QStringLiteral("wrap:")));
    QVERIFY(!stored.contains(QStringLiteral("new-token")));
    QVERIFY(!stored.contains(QStringLiteral("old-token")));
    // The old protected value is still intact and readable.
    QCOMPARE(failing.authToken(), QStringLiteral("old-token"));

    raw.remove(QStringLiteral("tp_auth_token"));
    raw.sync();
    QVERIFY(!failing.updateAuthToken(QStringLiteral("fresh-token"), &error));
    QVERIFY(!raw.contains(QStringLiteral("tp_auth_token")));
}

void TstOnboardingVm::testRedeemReportsTokenStorageFailureAndKeepsSettingsClean()
{
    FakeArtworkTransport fake;
    DeviceRegisterChannel channel(fake);
    channel.setBaseUrl(kHost);
    ArtworkReply reply;
    reply.status = 200;
    QJsonObject body;
    body.insert(QStringLiteral("device"), QStringLiteral("dev-fail"));
    body.insert(QStringLiteral("user"), QStringLiteral("usr-fail"));
    body.insert(QStringLiteral("home_scope"), QStringLiteral("scope-fail"));
    body.insert(QStringLiteral("token"), QStringLiteral("jwt-fail"));
    reply.body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    fake.script(QStringLiteral("POST"), kRegisterPath, reply);

    OnboardingService service(channel, wrappingCodec(true));
    OnboardingViewModel vm(service);
    bool succeeded = false;
    QObject::connect(&vm, &OnboardingViewModel::registrationSucceeded,
                     [&succeeded] { succeeded = true; });

    vm.redeemCode(QStringLiteral("river nacho gulp plywood"));
    QTRY_VERIFY(!vm.inFlight());
    QVERIFY(!succeeded);
    QVERIFY(!vm.isOnboarded());
    QVERIFY(!vm.errorMessage().isEmpty());
    QVERIFY(vm.errorMessage().contains(QStringLiteral("DPAPI"), Qt::CaseInsensitive));

    QSettings raw;
    QVERIFY(!raw.contains(QStringLiteral("tp_auth_token")));
    QVERIFY(!raw.contains(QStringLiteral("tp_device_id")));
    QVERIFY(!raw.contains(QStringLiteral("tp_user_id")));
    QVERIFY(!raw.value(QStringLiteral("tp_auth_token")).toString().contains(QStringLiteral("jwt-fail")));
}

QTEST_MAIN(TstOnboardingVm)
#include "tst_onboarding_vm.moc"
