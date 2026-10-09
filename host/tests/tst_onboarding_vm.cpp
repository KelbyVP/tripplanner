#include "TpNoModalDialogs.h"

#include "OnboardingViewModel.h"
#include "DeviceRegisterChannel.h"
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
    void testCreateReturnsSingleton();
    void anIdleWatchSettlesImmediately();
    void pollWhileTheChannelIsBusyDoesNothing();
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
    settings.sync();
    qputenv("TP_INVITE_CODE", "");
}

void TstOnboardingVm::cleanup()
{
    QSettings settings;
    settings.remove(QStringLiteral("tp_device_id"));
    settings.remove(QStringLiteral("tp_user_id"));
    settings.sync();
    qputenv("TP_INVITE_CODE", "");
}

void TstOnboardingVm::testInitialUnboardedState()
{
    FakeArtworkTransport fake;
    DeviceRegisterChannel channel(fake);
    OnboardingViewModel vm(channel);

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

    FakeArtworkTransport fake;
    DeviceRegisterChannel channel(fake);
    OnboardingViewModel vm(channel);

    QVERIFY(vm.isOnboarded());
}

void TstOnboardingVm::testCodeNormalization()
{
    FakeArtworkTransport fake;
    DeviceRegisterChannel channel(fake);
    OnboardingViewModel vm(channel);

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
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"), kRegisterPath,
                answer(200, QStringLiteral("device-1"), QStringLiteral("user-1")));

    DeviceRegisterChannel channel(fake);
    channel.setBaseUrl(kHost);
    OnboardingViewModel vm(channel);

    bool succeeded = false;
    QObject::connect(&vm, &OnboardingViewModel::registrationSucceeded,
                     [&succeeded] { succeeded = true; });

    vm.redeemCode(QStringLiteral(" river  nacho gulp plywood "));

    const ArtworkCall call = fake.calls().at(0);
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
    FakeArtworkTransport fake;
    DeviceRegisterChannel channel(fake);
    channel.setBaseUrl(kHost);
    OnboardingViewModel vm(channel);

    // Unknown code -> "We do not know that code. Check each word."
    fake.script(QStringLiteral("POST"), kRegisterPath,
                answer(400, QString(), QString(), QStringLiteral("no invite carries that code")));
    vm.redeemCode(QStringLiteral("unknown-code-here"));
    QTRY_COMPARE(vm.errorMessage(),
                 QStringLiteral("We do not know that code. Check each word."));
    QVERIFY(!vm.inFlight());

    fake.script(QStringLiteral("POST"), kRegisterPath,
                answer(400, QString(), QString(), QStringLiteral("no invite code provided")));
    vm.redeemCode(QStringLiteral("short"));
    QTRY_COMPARE(vm.errorMessage(),
                 QStringLiteral("Enter all 4 words of your invite code."));

    fake.script(QStringLiteral("POST"), kRegisterPath,
                answer(400, QString(), QString(), QStringLiteral("code used, sorry")));
    vm.redeemCode(QStringLiteral("word used comma"));
    QTRY_COMPARE(vm.errorMessage(),
                 QStringLiteral("That code was already used."));

    // Already redeemed -> "That code was already used."
    fake.script(QStringLiteral("POST"), kRegisterPath,
                answer(400, QString(), QString(), QStringLiteral("already been redeemed")));
    vm.redeemCode(QStringLiteral("used-code-four"));
    QTRY_COMPARE(vm.errorMessage(),
                 QStringLiteral("That code was already used."));
    QVERIFY(!vm.inFlight());

    // Offline / connection -> "No connection. Check Wi-Fi or cellular."
    ArtworkReply offline;
    offline.status = 0;
    offline.error = QStringLiteral("connection refused");
    fake.script(QStringLiteral("POST"), kRegisterPath, offline);
    vm.redeemCode(QStringLiteral("offline-here-four"));
    QTRY_COMPARE(vm.errorMessage(),
                 QStringLiteral("No connection. Check Wi-Fi or cellular."));
    QVERIFY(!vm.inFlight());
}

void TstOnboardingVm::anIdleWatchSettlesImmediately()
{
    FakeArtworkTransport fake;
    DeviceRegisterChannel channel(fake);
    OnboardingViewModel vm(channel);
    vm.redeemCode(QStringLiteral("no-host-four"));
    QVERIFY(!vm.inFlight());
    QVERIFY(!vm.errorMessage().isEmpty());
}

void TstOnboardingVm::pollWhileTheChannelIsBusyDoesNothing()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    DeviceRegisterChannel channel(fake);
    channel.setBaseUrl(kHost);
    OnboardingViewModel vm(channel);
    vm.redeemCode(QStringLiteral("first-code-one-two"));
    QVERIFY(vm.inFlight());
    QVERIFY(channel.inFlight());
    QTest::qWait(40);
    QVERIFY(channel.inFlight());
    QVERIFY(vm.inFlight());
}

void TstOnboardingVm::testHeadlessBootstrap()
{
    qputenv("TP_INVITE_CODE", "env-code-four");

    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"), kRegisterPath,
                answer(200, QStringLiteral("device-3"), QStringLiteral("user-3")));

    DeviceRegisterChannel channel(fake);
    channel.setBaseUrl(kHost);
    OnboardingViewModel vm(channel);

    // Env var path with an empty CLI code.
    QVERIFY(vm.processHeadlessBootstrap(QString()));
    const ArtworkCall call = fake.calls().at(0);
    const QJsonObject body = QJsonDocument::fromJson(call.json).object();
    QCOMPARE(body.value(QStringLiteral("code")).toString(), QStringLiteral("env-code-four"));
    QTRY_VERIFY(vm.isOnboarded());

    // Prefer the explicitly passed CLI code over the environment.
    FakeArtworkTransport fake2;
    fake2.script(QStringLiteral("POST"), kRegisterPath,
                 answer(200, QStringLiteral("device-4"), QStringLiteral("user-4")));
    DeviceRegisterChannel channel2(fake2);
    channel2.setBaseUrl(kHost);
    OnboardingViewModel vm2(channel2);
    QVERIFY(vm2.processHeadlessBootstrap(QStringLiteral("cli-code-four")));
    QTRY_VERIFY(vm2.isOnboarded());

    // No code anywhere -> false.
    qputenv("TP_INVITE_CODE", "");
    OnboardingViewModel vm3(channel2);
    QVERIFY(!vm3.processHeadlessBootstrap(QStringLiteral("  ")));
}

void TstOnboardingVm::testInFlightGuardPreventsRetries()
{
    FakeArtworkTransport fake;
    // Do not provide a reply immediately so request stays in flight
    DeviceRegisterChannel channel(fake);
    channel.setBaseUrl(kHost);
    OnboardingViewModel vm(channel);

    vm.redeemCode(QStringLiteral("first-code-one-two"));
    QVERIFY(vm.inFlight());

    // Attempting a second redemption or retry while in-flight must be safely ignored
    vm.redeemCode(QStringLiteral("second-code-three-four"));
    // The underlying channel only has the first call queued
    QCOMPARE(fake.calls().size(), 1);
    const ArtworkCall call = fake.calls().at(0);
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
    FakeArtworkTransport fake;
    DeviceRegisterChannel channel(fake);
    OnboardingViewModel vm(channel);

    QVERIFY(!vm.isOnboarded());

    QSignalSpy successSpy(&vm, &OnboardingViewModel::registrationSucceeded);
    QSignalSpy onboardedSpy(&vm, &OnboardingViewModel::isOnboardedChanged);

    vm.selectTraveler(QStringLiteral("kelby"));

    QVERIFY(vm.isOnboarded());
    QCOMPARE(successSpy.count(), 1);
    QCOMPARE(onboardedSpy.count(), 1);
    QCOMPARE(vm.currentTraveler(), QStringLiteral("Kelby"));

    QSettings settings;
    QCOMPARE(settings.value(QStringLiteral("tp_user_id")).toString(), QStringLiteral("usr_kelby"));
    QCOMPARE(settings.value(QStringLiteral("tp_device_id")).toString(), QStringLiteral("dev_kelby_phone"));
    QCOMPARE(settings.value(QStringLiteral("tp_traveler_key")).toString(), QStringLiteral("kelby"));
    QCOMPARE(settings.value(QStringLiteral("display_name")).toString(), QStringLiteral("Kelby"));

    // Select Jill
    vm.selectTraveler(QStringLiteral("jill"));
    QCOMPARE(vm.currentTraveler(), QStringLiteral("Jill"));
    QCOMPARE(settings.value(QStringLiteral("tp_user_id")).toString(), QStringLiteral("usr_jill"));

    // Select Clint
    vm.selectTraveler(QStringLiteral("clint"));
    QCOMPARE(vm.currentTraveler(), QStringLiteral("Clint"));
    QCOMPARE(settings.value(QStringLiteral("tp_user_id")).toString(), QStringLiteral("usr_clint"));

    // Select Dawnell
    vm.selectTraveler(QStringLiteral("dawnell"));
    QCOMPARE(vm.currentTraveler(), QStringLiteral("Dawnell"));
    QCOMPARE(settings.value(QStringLiteral("tp_user_id")).toString(), QStringLiteral("usr_dawnell"));
}

void TstOnboardingVm::testAvailableTravelers()
{
    FakeArtworkTransport fake;
    DeviceRegisterChannel channel(fake);
    OnboardingViewModel vm(channel);

    const QVariantList list = vm.availableTravelers();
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
    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"), kRegisterPath,
                answer(400, QString(), QString(), QStringLiteral("no invite carries that code")));
    DeviceRegisterChannel channel(fake);
    channel.setBaseUrl(kHost);
    OnboardingViewModel vm(channel);

    vm.redeemCode(QStringLiteral("bad-code-here-four"));
    QTRY_COMPARE(vm.errorMessage(),
                 QStringLiteral("We do not know that code. Check each word."));

    fake.script(QStringLiteral("POST"), kRegisterPath,
                answer(200, QStringLiteral("device-retry"), QStringLiteral("user-retry")));
    vm.retry();
    QTRY_VERIFY(vm.isOnboarded());
}

void TstOnboardingVm::testEmptyCodeShowsValidation()
{
    FakeArtworkTransport fake;
    DeviceRegisterChannel channel(fake);
    OnboardingViewModel vm(channel);

    vm.redeemCode(QStringLiteral("   "));
    QCOMPARE(vm.errorMessage(), QStringLiteral("Enter all 4 words of your invite code."));
    QVERIFY(!vm.inFlight());
}

void TstOnboardingVm::testDeviceLabelSetter()
{
    FakeArtworkTransport fake;
    DeviceRegisterChannel channel(fake);
    OnboardingViewModel vm(channel);

    QSignalSpy spy(&vm, &OnboardingViewModel::deviceLabelChanged);
    vm.setDeviceLabel(QStringLiteral("Kelby phone"));
    QCOMPARE(vm.deviceLabel(), QStringLiteral("Kelby phone"));
    QCOMPARE(spy.count(), 1);
    vm.setDeviceLabel(QStringLiteral("Kelby phone"));
    QCOMPARE(spy.count(), 1);
}

void TstOnboardingVm::testUnknownTravelerSelect()
{
    FakeArtworkTransport fake;
    DeviceRegisterChannel channel(fake);
    OnboardingViewModel vm(channel);

    vm.selectTraveler(QStringLiteral("guest"));
    QCOMPARE(vm.currentTraveler(), QStringLiteral("guest"));
    QSettings settings;
    QCOMPARE(settings.value(QStringLiteral("tp_traveler_key")).toString(), QStringLiteral("guest"));
    QCOMPARE(settings.value(QStringLiteral("tp_device_model")).toString(), QStringLiteral("Android Phone"));
}

void TstOnboardingVm::testCreateReturnsSingleton()
{
    OnboardingViewModel *a = OnboardingViewModel::create(nullptr, nullptr);
    OnboardingViewModel *b = OnboardingViewModel::instance();
    QCOMPARE(a, b);
}

QTEST_MAIN(TstOnboardingVm)
#include "tst_onboarding_vm.moc"
