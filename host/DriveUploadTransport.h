#pragma once

#include "capture/DriveBackupController.h"
#include "DriveHttp.h"

#include <kvp/auth/secretstore.h>

#include <QByteArray>
#include <QString>

#include <functional>

/// The capture backup's production wire. It lives in host/, inside the same
/// network exception the artwork channel already has: Qt Network compiles
/// only in TripPlannerNetwork, while the plan that decides stays in client/.
///
/// The capture file's bytes go from the phone straight into the traveler's
/// own Drive folder. Nothing is routed through memories.media - that channel
/// serves the shared trip's media over its own login, and per-traveler
/// backup is a different product to a different destination. Google Photos
/// is not a destination; the token sent here must carry the drive.file scope
/// and nothing wider.
///
/// The raw OAuth token is resolved from the platform secret store by the
/// target's token_ref at send time, so no raw token is ever carried on a
/// backup_targets row, in this object, or over the wire twice.
class DriveUploadTransport : public DriveTransport
{
public:
    /// The store is not owned and must outlive this.
    explicit DriveUploadTransport(const kvp::auth::ISecretStore &secrets,
                                  int timeoutMs = 30000);
    ~DriveUploadTransport() override;

    bool putFile(const DriveBackupTarget &target,
                 const CaptureRecord &row,
                 const QByteArray &bytes) override;

    /// The account's reported free space, or -1 when it cannot be learned.
    /// Unknown space decides nothing: the report informs, it does not block.
    qint64 freeBytes(const DriveBackupTarget &target) override;

    /// The OAuth client id this build consents with: the environment name
    /// TP_GOOGLE_DRIVE_CLIENT_ID when it is set, otherwise the Android client
    /// Kelby registered for com.kelbyvp.tripplanner, baked into the build. It
    /// is a public installed-app client id, not a secret, and no client
    /// secret exists in this repo.
    static QString oauthClientId();

    /// The consent URL for the drive.file scope: the effective client id,
    /// response_type=code, a PKCE S256 challenge over a verifier this call
    /// minted, the state the consent page must echo back, and the app's
    /// custom-scheme redirect_uri that the Android manifest's intent-filter
    /// answers. The redirect scheme is the client id reversed, per Google's
    /// installed-app convention. No client secret exists and none is asked
    /// for: the exchange stands on the PKCE pair.
    QString consentUrl();

    /// The code verifier the last consentUrl minted. The challenge on that
    /// URL is its S256 hash, and the code exchange posts it as code_verifier.
    QString codeVerifier() const;

    /// The state the last consentUrl minted. A redirect whose state is not
    /// this one is refused before its code is read.
    QString pendingState() const;

    /// Exchanges an authorization code for an access token at Google's token
    /// endpoint. The exchange is asynchronous: the call returns before the
    /// reply has arrived, and `completion` gets the access-token string, or
    /// empty when the exchange was refused - lastState says why.
    void exchangeCode(const QString &code,
                      const std::function<void(const QString &accessToken)> &completion);

    /// The traveler's own Drive folder: found by name before it is made, so
    /// a second consent does not pile up a second folder, created through the
    /// Drive files API under drive.file when there is none. `completion` gets
    /// the folder id, or empty when the API refused - the plan records no
    /// target and the phone keeps every file. Asynchronous like exchangeCode.
    void ensureOwnFolder(const QString &accessToken,
                         const std::function<void(const QString &folderId)> &completion);

    /// The account the token was minted for, as Drive reports it: the display
    /// name, falling back to the email address. `completion` gets it, or empty
    /// when Drive does not say - the row then carries an account the traveler
    /// knows by its folder. Asynchronous like exchangeCode.
    void accountLabel(const QString &accessToken,
                      const std::function<void(const QString &accountId)> &completion);

    /// How the last attempt ended: uploaded | no_token | an HTTP status or a
    /// transport error string.
    QString lastState() const;

    /// Test-only: point the DriveHttp endpoints at a scripted local server.
    void setScriptEndpoints(const QString &tokenUrl, const QString &filesUrl,
                            const QString &aboutUrl);

private:
    QString resolveToken(const DriveBackupTarget &target) const;

    const kvp::auth::ISecretStore &m_secrets;
    DriveHttp m_http;
    int m_timeoutMs;
    mutable QString m_lastState;
    QString m_codeVerifier;
    QString m_pendingState;
};
