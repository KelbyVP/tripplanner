#pragma once

#include "capture/DriveSignIn.h"

#include <QString>

#include <functional>

class DriveUploadTransport;

class DriveConsentSignIn;

DriveConsentSignIn *driveConsentPending();
void setDriveConsentPending(DriveConsentSignIn *signIn);

/// How a consent page is opened. An empty `openPage` is production: desktop
/// opens the URL and Android asks Play Services. A caller that supplies
/// `openPage` gets that answer instead, on every platform, so a scripted
/// redirect can run without a browser.
struct DriveConsentConfig {
    std::function<bool(const QString &url)> openPage;
};

/// The activity-result code Play Services consent is started with. It has to
/// fit in 16 bits: a wider code comes back truncated, the receiver drops the
/// grant, and Connect stays on screen.
int driveAuthRequestCode();

/// True when `received` is the code this build started, including the low 16
/// bits Android keeps of it.
bool driveAuthRequestMatches(int received);

/// Delays after the consent sheet closes, in milliseconds. Attempt 0 is the
/// immediate read. A negative answer means that attempt is past the budget:
/// one read was missing the grant Play Services writes a moment later, and
/// Connect stayed on screen.
int driveGrantPollDelayMs(int attempt);

/// The production Drive sign-in: the half the client tree refuses to hold,
/// because opening a consent page is a URL and a socket and the client is
/// neither. It opens the transport's consent URL - the PKCE contract the
/// tests pin - and completes with the account, the folder, and the token the
/// consent returned, or with an empty token, which is no consent and stores
/// nothing.
///
/// Desktop opens the page with QDesktopServices and waits for nothing: the
/// redirect has no desktop reader yet, and a consent that cannot come back is
/// a consent that stores nothing. Android asks Play Services for the account
/// sheet. That sheet returns to DriveConsentActivity, which reads the grant.
/// A missed result is polled again until the budget in driveGrantPollDelayMs
/// runs out. The browser custom-scheme path remains for desktop tests.
///
/// The HTTP stays in the transport: the token exchange and the folder are
/// its calls, this half only decides what the redirect said and hands the
/// completion the result. A state mismatch, an error answer, or a refused
/// exchange all complete with an empty token, so the plan behind the seam
/// stores nothing and the phone file stays where it was.
class DriveConsentSignIn final : public DriveSignIn
{
public:
    /// The transport is not owned and must outlive this.
    explicit DriveConsentSignIn(DriveUploadTransport *transport,
                                DriveConsentConfig config = {});
    ~DriveConsentSignIn() override;

    void startSignIn(const QString &scopeId,
                     const std::function<void(const QString &accountId,
                                              const QString &folderId,
                                              bool ok)> &completion) override;

    /// The redirect the consent page returned to the app's custom scheme.
    /// True when this sign-in consumed it - including when the answer is a
    /// refusal, which completes with ok=false and stores nothing.
    /// False when no consent is pending or the URL is on another scheme, so
    /// a stranger VIEW intent never cancels a live sign-in.
    bool acceptRedirect(const QString &url);

    /// A launched consent redirect, scripted or from a desktop browser:
    /// callable with the same string. The answer is consumed and completed
    /// exactly as acceptRedirect completes it.
    bool acceptLaunchUrl(const QString &url);

private:
    bool openConsentPage(const QString &url);
    QString pendingScopeId();

    DriveUploadTransport *m_transport;
    DriveConsentConfig m_config;
    std::function<void(const QString &accountId, const QString &folderId,
                       bool ok)> m_completion;
    bool m_pending{false};
    bool m_exchanging{false};
};
