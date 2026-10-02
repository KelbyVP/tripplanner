#pragma once

#include "capture/DriveBackupController.h"

#include <QString>

#include <functional>

class DriveUploadTransport;

/// The activity-result code Play Services consent is started with. It has to
/// fit in 16 bits: a wider code comes back truncated, the receiver drops the
/// grant, and Connect stays on screen.
int driveAuthRequestCode();

/// True when `received` is the code this build started, including the low 16
/// bits Android keeps of it.
bool driveAuthRequestMatches(int received);

/// The production Drive sign-in: the half the client tree refuses to hold,
/// because opening a consent page is a URL and a socket and the client is
/// neither. It opens the transport's consent URL - the PKCE contract the
/// tests pin - and completes with the account, the folder, and the token the
/// consent returned, or with an empty token, which is no consent and stores
/// nothing.
///
/// Desktop opens the page with QDesktopServices and waits for nothing: the
/// redirect has no desktop reader yet, and a consent that cannot come back is
/// a consent that stores nothing. Android opens the page the way
/// host/UpdateApplier.cpp starts an activity - an ACTION_VIEW intent the
/// browser answers - and reads the VIEW redirect back through the existing
/// QtActivity, whose new-intent listeners receive every intent the manifest's
/// intent-filter answers. No second activity is created.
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
    explicit DriveConsentSignIn(DriveUploadTransport *transport);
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

    /// Test-only: arm the sign-in with a completion and a pending consent
    /// without opening a page, so a scripted acceptLaunchUrl can prove the
    /// async ordering. Production never calls it.
    void armForTest(const std::function<void(const QString &accountId,
                                             const QString &folderId,
                                             bool ok)> &completion);

private:
    bool openConsentPage(const QString &url);
    QString pendingScopeId();

    DriveUploadTransport *m_transport;
    std::function<void(const QString &accountId, const QString &folderId,
                       bool ok)> m_completion;
    bool m_pending{false};
    bool m_exchanging{false};
};
