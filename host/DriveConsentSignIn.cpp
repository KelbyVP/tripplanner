#include "DriveConsentSignIn.h"

#include "DriveOAuth.h"
#include "DriveUploadTransport.h"

#include <QDesktopServices>
#include <QUrl>

#ifdef Q_OS_ANDROID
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

#endif // Q_OS_ANDROID

} // namespace

DriveConsentSignIn::DriveConsentSignIn(DriveUploadTransport *transport)
    : m_transport(transport)
{
#ifdef Q_OS_ANDROID
    driveIntentPump();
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
                             const QString &token)> &completion)
{
    // The scope needs no carrying here: the completion the ViewModel wired
    // already closes over the traveler who asked, and Drive's answer is that
    // same traveler's own account.
    Q_UNUSED(scopeId);
    m_completion = completion;
    m_pending = openConsentPage(m_transport->consentUrl());
    if (!m_pending) {
        // The consent page never opened: no consent can come back, so the
        // completion says so with an empty token, and nothing is stored.
        const auto refused = m_completion;
        m_completion = {};
        if (refused)
            refused(QString(), QString(), QString());
        return;
    }
    g_pendingSignIn = this;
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
            completion(QString(), QString(), QString());
        return true;
    }

    // The exchange, the folder, and the account ride DriveHttp and come back
    // asynchronously: acceptRedirect has already returned by the time the
    // queued finished fires, and the completion still receives the access-token
    // string. The token, the folder, and the account never block the caller.
    m_transport->exchangeCode(decision.code,
        [this, completion](const QString &token) {
            if (token.isEmpty()) {
                // The exchange the verifier stood behind did not answer with a
                // token: no consent, nothing stored.
                if (completion)
                    completion(QString(), QString(), QString());
                return;
            }
            m_transport->ensureOwnFolder(token,
                [this, completion, token](const QString &folderId) {
                    m_transport->accountLabel(token,
                        [this, completion, token, folderId](const QString &accountId) {
                            if (completion)
                                completion(accountId, folderId, token);
                        });
                });
        });
    return true;
}

bool DriveConsentSignIn::acceptLaunchUrl(const QString &url)
{
    return acceptRedirect(url);
}

void DriveConsentSignIn::armForTest(
    const std::function<void(const QString &accountId, const QString &folderId,
                             const QString &token)> &completion)
{
    m_completion = completion;
    m_pending = true;
}
