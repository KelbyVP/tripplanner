#include "DriveConsentSignIn.h"

#include "AndroidIds.h"

#include "DriveOAuth.h"
#include "DriveUploadTransport.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QGuiApplication>
#include <QTimer>
#include <QUrl>

// Activity results on Android keep 16 bits. 0x445256 came back as 0x5256,
// the receiver returned without storing the grant, and Connect stayed up.
constexpr int kDriveAuthRequest = 41;

int driveAuthRequestCode()
{
    return kDriveAuthRequest;
}

bool driveAuthRequestMatches(int received)
{
    return received == kDriveAuthRequest
        || (received & 0xFFFF) == kDriveAuthRequest;
}

int driveGrantPollDelayMs(int attempt)
{
    switch (attempt) {
    case 0:
        return 0;
    case 1:
        return 400;
    case 2:
        return 1000;
    case 3:
        return 2000;
    case 4:
        return 4000;
    case 5:
        return 8000;
    default:
        return -1;
    }
}

#ifdef Q_OS_ANDROID
#include <QJniEnvironment>
#include <QJniObject>
#include <QtCore/qcoreapplication_platform.h>
#include <QtCore/private/qandroidextras_p.h>
#endif

namespace {

// The one sign-in a process holds while a consent is on the table. The
// Android intent pump forwards to it; an absent one means no consent is
// pending and every VIEW intent is somebody else's.
DriveConsentSignIn *g_pendingSignIn = nullptr;

#ifdef Q_OS_ANDROID

// QtActivity hands every intent the manifest's intent-filter answers to Qt's
// new-intent listeners. One pump serves the sign-in: the redirect the consent
// page returns lands here and goes to whichever sign-in is pending.
class DriveIntentPump final : public QtAndroidPrivate::NewIntentListener
{
public:
    bool handleNewIntent(JNIEnv *env, jobject intent) override
    {
        Q_UNUSED(env);
        if (!g_pendingSignIn)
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
        return g_pendingSignIn->acceptRedirect(text.toString());
    }
};

QtAndroidPrivate::NewIntentListener *driveIntentPump()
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
std::function<void(const QString &)> g_driveAuthDone;
bool g_resolutionLaunched = false;
bool g_grantPollsScheduled = false;

void deliverDriveAuthToken(const QString &token);
void pollGrantedAccess();
void scheduleGrantPolls();

void deliverDriveAuthToken(const QString &token)
{
    g_resolutionLaunched = false;
    g_grantPollsScheduled = false;
    auto done = std::move(g_driveAuthDone);
    g_driveAuthDone = nullptr;
    if (done)
        done(token);
}

void postDriveAuth(const std::function<void()> &fn)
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

DriveAuthResultReceiver *driveAuthReceiver()
{
    static DriveAuthResultReceiver receiver;
    return &receiver;
}

void nativeOnDriveToken(JNIEnv *, jclass, jstring token)
{
    QString text;
    if (token) {
        const QJniObject wrapped(token);
        if (wrapped.isValid())
            text = wrapped.toString();
    }
    postDriveAuth([text] { deliverDriveAuthToken(text); });
}

void nativeOnDriveResolution(JNIEnv *, jclass, jobject pending)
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

void nativeOnDriveUnresolved(JNIEnv *, jclass)
{
}

void nativeOnDriveSheetClosed(JNIEnv *, jclass)
{
    postDriveAuth([] { scheduleGrantPolls(); });
}

void nativeOnDriveFailure(JNIEnv *, jclass, jstring message)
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

void registerDriveAuthorizer()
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

void scheduleGrantPolls()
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

void pollGrantedAccess()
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

void installResumeProbe()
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

void requestDriveAccess(const std::function<void(const QString &)> &done)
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

#endif // Q_OS_ANDROID

} // namespace

DriveConsentSignIn::DriveConsentSignIn(DriveUploadTransport *transport,
                                       DriveConsentConfig config)
    : m_transport(transport)
    , m_config(std::move(config))
{
#ifdef Q_OS_ANDROID
    driveIntentPump();
    // Later uploads ask Play Services for a fresh access token. The grant
    // from Connect is enough; the traveler is not sent through the browser.
    m_transport->setAccessRefresher([](const std::function<void(const QString &)> &done) {
        requestDriveAccess(done);
    });
#endif
}

DriveConsentSignIn::~DriveConsentSignIn()
{
    if (g_pendingSignIn == this)
        g_pendingSignIn = nullptr;
}

void DriveConsentSignIn::startSignIn(
    const QString &scopeId,
    const std::function<void(const QString &accountId,
                             const QString &folderId,
                             bool ok)> &completion)
{
    // The scope is handed to the transport so the pending consent is recorded
    // for it before the URL returns; a redirect that answers later is matched
    // back to that scope, and the exchange stores the token under its ref.
    m_completion = completion;
    m_exchanging = false;
    // A supplied opener replaces both the desktop browser and Play Services.
    // The redirect tests feed the answer themselves.
    if (m_config.openPage) {
        m_pending = m_config.openPage(m_transport->consentUrl(scopeId));
        if (!m_pending) {
            const auto refused = m_completion;
            m_completion = {};
            if (refused)
                refused(QString(), QString(), false);
            return;
        }
        g_pendingSignIn = this;
        return;
    }
#ifdef Q_OS_ANDROID
    // The browser custom-scheme redirect is what Google answers with
    // "Custom URI scheme is not enabled". Play Services uses the Android
    // client (package + signing cert) and shows the account picker instead.
    m_transport->consentUrl(scopeId);
    m_pending = true;
    g_pendingSignIn = this;
    requestDriveAccess([this](const QString &token) {
        m_pending = false;
        if (g_pendingSignIn == this)
            g_pendingSignIn = nullptr;
        const auto done = m_completion;
        m_completion = {};
        if (token.isEmpty()) {
            if (done)
                done(QString(), QString(), false);
            return;
        }
        m_transport->storeGrantedAccess(token, 3600);
        // The account is saved now. Folder and label lookup must not keep
        // Connect on screen for another pair of 30-second transfers.
        if (done)
            done(QString(), QString(), true);
        m_transport->ensureOwnFolder(token,
            [done, token, transport = m_transport](const QString &folderId) {
                transport->accountLabel(token,
                    [done, folderId](const QString &accountId) {
                        if (done && !folderId.isEmpty())
                            done(accountId, folderId, true);
                    });
            });
    });
    return;
#endif
    m_pending = openConsentPage(m_transport->consentUrl(scopeId));
    if (!m_pending) {
        // The consent page never opened: no consent can come back, so the
        // completion says so with ok=false, and nothing is stored.
        const auto refused = m_completion;
        m_completion = {};
        if (refused)
            refused(QString(), QString(), false);
        return;
    }
    g_pendingSignIn = this;
}

QString DriveConsentSignIn::pendingScopeId()
{
    return m_transport->pendingScopeId();
}

bool DriveConsentSignIn::openConsentPage(const QString &url)
{
#ifdef Q_OS_ANDROID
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
#else
    return QDesktopServices::openUrl(QUrl(url));
#endif
}

bool DriveConsentSignIn::acceptRedirect(const QString &url)
{
    // A second delivery while the first exchange is still in flight is the
    // same consent arriving twice: ignored, so it never completes twice. This
    // check precedes the pending check so a duplicate keeps being "consumed"
    // without ever completing the answer again.
    if (m_exchanging)
        return true;
    if (!m_pending)
        return false;
    // A stranger URL on another scheme is somebody else's intent: this
    // sign-in neither consumes it nor cancels itself for it.
    const QUrl ourRedirect(
        driveRedirectUri(DriveUploadTransport::oauthClientId()));
    const QUrl parsed(url);
    if (!parsed.isValid()
        || parsed.scheme().compare(ourRedirect.scheme(), Qt::CaseInsensitive) != 0)
        return false;

    m_exchanging = true;
    m_pending = false;
    if (g_pendingSignIn == this)
        g_pendingSignIn = nullptr;
    const auto completion = m_completion;
    m_completion = {};

    const DriveRedirectDecision decision =
        driveParseRedirect(url, m_transport->pendingState());
    if (!decision.ok) {
        // An error answer or a state mismatch: no consent, nothing stored.
        if (completion)
            completion(QString(), QString(), false);
        return true;
    }

    // The exchange, the folder, and the account ride DriveHttp and come back
    // asynchronously: acceptRedirect has already returned by the time the
    // queued finished fires, and the completion still receives the account, the
    // folder, and whether it was a consent. The token never blocks the caller
    // and is never handed to the plan - the transport stores it under the
    // scope's token_ref and the plan only keeps that ref.
    m_transport->exchangeCode(decision.code,
        [this, completion](const QString &token) {
            if (token.isEmpty()) {
                // The exchange the verifier stood behind did not answer with a
                // token: no consent, nothing stored.
                if (completion)
                    completion(QString(), QString(), false);
                return;
            }
            m_transport->ensureOwnFolder(token,
                [this, completion, token](const QString &folderId) {
                    m_transport->accountLabel(token,
                        [this, completion, token, folderId](const QString &accountId) {
                            if (completion)
                                completion(accountId, folderId, true);
                        });
                });
        });
    return true;
}

bool DriveConsentSignIn::acceptLaunchUrl(const QString &url)
{
    return acceptRedirect(url);
}
