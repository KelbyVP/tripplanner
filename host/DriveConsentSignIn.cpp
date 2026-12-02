#include "DriveConsentSignIn.h"

#include "AndroidDriveAuthorizer.h"
#include "DesktopDriveConsent.h"
#include "DriveOAuth.h"
#include "DriveUploadTransport.h"

#include <QCoreApplication>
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

namespace {

// The one sign-in a process holds while a consent is on the table. The
// Android intent pump forwards to it; an absent one means no consent is
// pending and every VIEW intent is somebody else's.
DriveConsentSignIn *g_pendingSignIn = nullptr;


} // namespace

DriveConsentSignIn *driveConsentPending()
{
    return g_pendingSignIn;
}

void setDriveConsentPending(DriveConsentSignIn *signIn)
{
    g_pendingSignIn = signIn;
}

DriveConsentSignIn::DriveConsentSignIn(DriveUploadTransport *transport,
                                       DriveConsentConfig config)
    : m_transport(transport)
    , m_config(std::move(config))
{
#ifdef Q_OS_ANDROID
    installAndroidDriveAuthorizer(m_transport);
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
    requestAndroidDriveAccess([this](const QString &token) {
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
    return openAndroidConsentPage(url);
#else
    return DesktopDriveConsent::openPage(url);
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
