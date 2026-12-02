#include "AndroidDriveAuthorizer.h"

#include "AndroidIds.h"
#include "DriveConsentSignIn.h"
#include "DriveUploadTransport.h"

#include <QCoreApplication>
#include <QGuiApplication>
#include <QTimer>

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#include <QtCore/private/qandroidextras_p.h>


// QtActivity hands every intent the manifest's intent-filter answers to Qt's
// new-intent listeners. One pump serves the sign-in: the redirect the consent
// page returns lands here and goes to whichever sign-in is pending.
class DriveIntentPump final : public QtAndroidPrivate::NewIntentListener
{
public:
    bool handleNewIntent(JNIEnv *env, jobject intent) override
    {
        Q_UNUSED(env);
        if (!driveConsentPending())
            return false;
        const QJniObject jIntent(intent);
        const QJniObject data =
            jIntent.callObjectMethod("getData", "()Landroid/net/Uri;");
        if (!data.isValid())
            return false;
        const QJniObject text =
            data.callObjectMethod("toString", "()Ljava/lang/String;");
        if (!text.isValid())
            return false;
        return driveConsentPending()->acceptRedirect(text.toString());
    }
};

static QtAndroidPrivate::NewIntentListener *driveIntentPump()
{
    static DriveIntentPump pump;
    static const bool registered = []() {
        QtAndroidPrivate::registerNewIntentListener(&pump);
        return true;
    }();
    Q_UNUSED(registered);
    return &pump;
}

// Play Services returns the access token. One request at a time: a second
// call while the account picker is up completes empty rather than stacking
// two consent screens.
static std::function<void(const QString &)> g_driveAuthDone;
static bool g_resolutionLaunched = false;
static bool g_grantPollsScheduled = false;

static void deliverDriveAuthToken(const QString &token);
static void pollGrantedAccess();
static void scheduleGrantPolls();

static void deliverDriveAuthToken(const QString &token)
{
    g_resolutionLaunched = false;
    g_grantPollsScheduled = false;
    auto done = std::move(g_driveAuthDone);
    g_driveAuthDone = nullptr;
    if (done)
        done(token);
}

static void postDriveAuth(const std::function<void()> &fn)
{
    QObject *app = QCoreApplication::instance();
    if (!app) {
        fn();
        return;
    }
    QMetaObject::invokeMethod(app, fn, Qt::QueuedConnection);
}

class DriveAuthResultReceiver final : public QAndroidActivityResultReceiver
{
public:
    void handleActivityResult(int receiverRequestCode, int resultCode,
                              const QJniObject &data) override
    {
        if (!driveAuthRequestMatches(receiverRequestCode))
            return;
        // RESULT_OK is -1. Anything else is the traveler closing the sheet.
        if (resultCode != -1 || !data.isValid()) {
            // A dropped or cancelled result still asks Play Services. A real
            // grant comes back as a token; a cancel stays unresolved.
            pollGrantedAccess();
            return;
        }
        const QJniObject context = QNativeInterface::QAndroidApplication::context();
        const QJniObject token = QJniObject::callStaticObjectMethod(
            TP_ANDROID_PACKAGE_JNI "/DriveAuthorizer", "tokenFromIntent",
            "(Landroid/content/Context;Landroid/content/Intent;)Ljava/lang/String;",
            context.object(), data.object());
        const QString text = token.isValid() ? token.toString() : QString();
        if (text.isEmpty())
            pollGrantedAccess();
        else
            deliverDriveAuthToken(text);
    }
};

static DriveAuthResultReceiver *driveAuthReceiver()
{
    static DriveAuthResultReceiver receiver;
    return &receiver;
}

static void nativeOnDriveToken(JNIEnv *, jclass, jstring token)
{
    QString text;
    if (token) {
        const QJniObject wrapped(token);
        if (wrapped.isValid())
            text = wrapped.toString();
    }
    postDriveAuth([text] { deliverDriveAuthToken(text); });
}

static void nativeOnDriveResolution(JNIEnv *, jclass, jobject pending)
{
    if (!pending) {
        postDriveAuth([] { deliverDriveAuthToken(QString()); });
        return;
    }
    // The consent sheet is ours. Qt's receiver was handed a result it did
    // not keep, and Connect stayed up after Allow.
    const QJniObject held(pending);
    postDriveAuth([held] {
        g_resolutionLaunched = true;
        const QJniObject context = QNativeInterface::QAndroidApplication::context();
        if (!context.isValid()) {
            deliverDriveAuthToken(QString());
            return;
        }
        QJniObject::callStaticMethod<void>(
            TP_ANDROID_PACKAGE_JNI "/DriveAuthorizer", "launchConsent",
            "(Landroid/content/Context;Landroid/app/PendingIntent;)V",
            context.object(), held.object());
    });
}

static void nativeOnDriveUnresolved(JNIEnv *, jclass)
{
}

static void nativeOnDriveSheetClosed(JNIEnv *, jclass)
{
    postDriveAuth([] { scheduleGrantPolls(); });
}

static void nativeOnDriveFailure(JNIEnv *, jclass, jstring message)
{
    QString text;
    if (message) {
        const QJniObject wrapped(message);
        if (wrapped.isValid())
            text = wrapped.toString();
    }
    qWarning("drive auth: %s", qPrintable(text));
    postDriveAuth([] { deliverDriveAuthToken(QString()); });
}

static void registerDriveAuthorizer()
{
    static const bool registered = []() {
        QJniEnvironment env;
        JNINativeMethod methods[] = {
            {"nativeOnToken", "(Ljava/lang/String;)V",
             reinterpret_cast<void *>(nativeOnDriveToken)},
            {"nativeOnResolution", "(Landroid/app/PendingIntent;)V",
             reinterpret_cast<void *>(nativeOnDriveResolution)},
            {"nativeOnFailure", "(Ljava/lang/String;)V",
             reinterpret_cast<void *>(nativeOnDriveFailure)},
            {"nativeOnUnresolved", "()V",
             reinterpret_cast<void *>(nativeOnDriveUnresolved)},
            {"nativeOnSheetClosed", "()V",
             reinterpret_cast<void *>(nativeOnDriveSheetClosed)},
        };
        env.registerNativeMethods(TP_ANDROID_PACKAGE_JNI "/DriveAuthorizer", methods, 5);
        return true;
    }();
    Q_UNUSED(registered);
}

static void scheduleGrantPolls()
{
    if (g_grantPollsScheduled || !g_driveAuthDone)
        return;
    g_grantPollsScheduled = true;
    QObject *owner = QCoreApplication::instance();
    if (!owner)
        return;
    for (int attempt = 0;; ++attempt) {
        const int delay = driveGrantPollDelayMs(attempt);
        if (delay < 0)
            break;
        QTimer::singleShot(delay, owner, [] { pollGrantedAccess(); });
    }
    const int last = driveGrantPollDelayMs(5);
    QTimer::singleShot(last + 4000, owner, [] {
        if (!g_driveAuthDone || !g_resolutionLaunched)
            return;
        deliverDriveAuthToken(QString());
    });
}

static void pollGrantedAccess()
{
    if (!g_driveAuthDone || !g_resolutionLaunched)
        return;
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid())
        return;
    // The consent sheet has closed. authorize() again returns the token the
    // activity result failed to deliver, and does not open another sheet.
    QJniObject::callStaticMethod<void>(
        TP_ANDROID_PACKAGE_JNI "/DriveAuthorizer", "poll",
        "(Landroid/content/Context;)V", context.object());
}

static void installResumeProbe()
{
    static const bool once = []() {
        if (auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
            QObject::connect(app, &QGuiApplication::applicationStateChanged, app,
                             [](Qt::ApplicationState state) {
                                 if (state == Qt::ApplicationState::ApplicationActive)
                                     pollGrantedAccess();
                             });
        }
        return true;
    }();
    Q_UNUSED(once);
}

static void requestDriveAccess(const std::function<void(const QString &)> &done)
{
    if (g_driveAuthDone && g_resolutionLaunched) {
        const auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
        const bool sheetStillUp = !app
            || app->applicationState() != Qt::ApplicationState::ApplicationActive;
        if (sheetStillUp) {
            if (done)
                done(QString());
            return;
        }
    }
    registerDriveAuthorizer();
    installResumeProbe();
    g_resolutionLaunched = false;
    g_grantPollsScheduled = false;
    g_driveAuthDone = done;
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid()) {
        deliverDriveAuthToken(QString());
        return;
    }
    QJniObject::callStaticMethod<void>(
        TP_ANDROID_PACKAGE_JNI "/DriveAuthorizer", "begin",
        "(Landroid/content/Context;)V", context.object());
}

void installAndroidDriveAuthorizer(DriveUploadTransport *transport)
{
    driveIntentPump();
    if (!transport)
        return;
    transport->setAccessRefresher([](const std::function<void(const QString &)> &done) {
        requestDriveAccess(done);
    });
}

void requestAndroidDriveAccess(const std::function<void(const QString &)> &done)
{
    requestDriveAccess(done);
}

bool openAndroidConsentPage(const QString &url)
{
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid())
        return false;
    const QJniObject action =
        QJniObject::fromString(QStringLiteral("android.intent.action.VIEW"));
    QJniObject intent("android/content/Intent", "(Ljava/lang/String;)V",
                      action.object<jstring>());
    const QJniObject uri = QJniObject::callStaticObjectMethod(
        "android/net/Uri", "parse", "(Ljava/lang/String;)Landroid/net/Uri;",
        QJniObject::fromString(url).object<jstring>());
    if (!uri.isValid())
        return false;
    intent.callObjectMethod("setData",
                            "(Landroid/net/Uri;)Landroid/content/Intent;",
                            uri.object());
    intent.callObjectMethod("addFlags", "(I)Landroid/content/Intent;",
                            jint(0x10000000 /* FLAG_ACTIVITY_NEW_TASK */));
    context.callMethod<void>("startActivity", "(Landroid/content/Intent;)V",
                             intent.object());
    return true;
}

#else

void installAndroidDriveAuthorizer(DriveUploadTransport *transport)
{
    Q_UNUSED(transport);
}

void requestAndroidDriveAccess(const std::function<void(const QString &)> &done)
{
    if (done)
        done(QString());
}

bool openAndroidConsentPage(const QString &url)
{
    Q_UNUSED(url);
    return false;
}

#endif
