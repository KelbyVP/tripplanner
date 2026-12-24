#pragma once

#include "capture/DriveTransport.h"
#include "DriveHttp.h"
#include "TokenProtection.h"

#include <kvp/auth/secretstore.h>

#include <QByteArray>
#include <QJsonObject>
#include <QString>

#include <functional>
#include <memory>

class DriveReadWorker;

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
    /// The store is not owned and must outlive this. It is non-const because
    /// consentUrl persists the pending consent (the scope and the verifier)
    /// into it, and a refresh writes the token record back out.
    explicit DriveUploadTransport(kvp::auth::ISecretStore &secrets,
                                  int timeoutMs = 30000);
    DriveUploadTransport(kvp::auth::ISecretStore &secrets,
                         const TokenCodec &codec,
                         int timeoutMs = 30000);
    ~DriveUploadTransport() override;

    /// The PR 1 sync stub: false, no HTTP. Real uploads go through
    /// putFileLater, which opens the file on a worker and posts a multipart
    /// body.
    bool putFile(const DriveBackupTarget &target,
                 const CaptureRecord &row,
                 const QByteArray &bytes) override;

    /// The PR 1 sync stub: -1, no HTTP. The pass never reads this; the
    /// controller caches a free-space answer through refreshFree and the
    /// report reads only that cache.
    qint64 freeBytes(const DriveBackupTarget &target) override;
    void queryFreeBytesAsync(const DriveBackupTarget &target,
                             const std::function<void(qint64)> &done) override;

    /// The real upload. Opens `absolutePath` on a worker, builds the multipart
    /// body, and posts it to the Drive files API. `done` fires with true when
    /// the bytes are accepted, false when the open failed or the API refused -
    /// a failed copy leaves the phone file exactly where it was.
    void putFileLater(const DriveBackupTarget &target, const CaptureRecord &row,
                      const QString &absolutePath,
                      const std::function<void(bool)> &done) override;

    /// Uploads the sanitized `index.json` manifest into the target's folder.
    /// Refuses an empty folder id or empty manifest before any HTTP, so the
    /// manifest can never land in the Drive root without `parents`.
    void putManifestLater(const DriveBackupTarget &target,
                          const QByteArray &manifestBytes,
                          const std::function<void(bool)> &done) override;

    /// The OAuth client id this build consents with: the environment name
    /// TP_GOOGLE_DRIVE_CLIENT_ID when it is set, otherwise the Android client
    /// Kelby registered for com.kelbyvp.tripplanner, baked into the build. It
    /// is a public installed-app client id, not a secret, and no client
    /// secret exists in this repo.
    static QString oauthClientId();
    static QString oauthClientSecret();

    QString consentUrl(const QString &scopeId,
                       const QString &redirectUriOverride = QString());

    QString pendingScopeId() const;
    QString pendingRedirectUri() const;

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
                      const std::function<void(const QString &accessToken)> &completion,
                      const QString &redirectUriOverride = QString());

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

    /// The refresh token minted by the last consent exchange, resolved for the
    /// scope that consented, or empty when there is none. A refresh answers a
    /// token that has no fresh access token.
    QString refreshTokenFor(const QString &scopeId) const;

    /// Stores an access token Play Services already granted for the scope
    /// `consentUrl` persisted. There is no refresh token and no token-endpoint
    /// exchange: the Android account picker hands the access token over, and a
    /// later upload asks Play Services again when this one will not do.
    void storeGrantedAccess(const QString &accessToken, int expiresIn);

    /// When set, an upload asks this for the access token instead of the
    /// stored refresh token. Android points it at Play Services. Desktop and
    /// the host tests leave it empty, so the refresh path stays the one they
    /// already pin. `done` is always called, with an empty token when the
    /// picker did not grant one.
    void setAccessRefresher(
        const std::function<void(const std::function<void(const QString &)> &)> &fn);

    /// Called when Google says the refresh token is invalid (invalid_grant).
    /// The transport calls this and keeps going; the composition root points
    /// it at the controller's noteGrantRevoked, so the revoked scope's target
    /// and token are cleared and targets.json is rewritten. Host tests leave it
    /// empty.
    void setOnGrantRevoked(const std::function<void(const QString &scopeId)> &fn);

    /// Test-only: point the DriveHttp endpoints at a scripted local server.
    void setScriptEndpoints(const QString &tokenUrl, const QString &filesUrl,
                            const QString &aboutUrl);

private:
    bool decodeStoredRecord(const QString &key, const QString &encoded,
                            QJsonObject *record) const;
    QString resolveToken(const DriveBackupTarget &target);
    void refresh(const QString &scopeId,
                 const std::function<void(const QString &accessToken)> &completion);

    void deliverRead(const DriveBackupTarget &target, bool opened,
                     const QByteArray &multipart,
                     const std::function<void(bool)> &done);
    void uploadMultipart(const DriveBackupTarget &target,
                         const QByteArray &multipart,
                         const std::function<void(bool)> &done);

    kvp::auth::ISecretStore &m_secrets;
    TokenCodec m_codec;
    DriveHttp m_http;
    std::unique_ptr<DriveReadWorker> m_reads;
    int m_timeoutMs;
    mutable QString m_lastState;
    QString m_codeVerifier;
    QString m_pendingState;
    QString m_pendingScopeId;
    QString m_pendingRedirectUri;
    std::function<void(const QString &)> m_onGrantRevoked;
    std::function<void(const std::function<void(const QString &)> &)> m_accessRefresher;
    bool m_exchanging{false};
    bool m_exchanged{false};
};
