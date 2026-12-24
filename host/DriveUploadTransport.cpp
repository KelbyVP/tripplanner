#include "DriveUploadTransport.h"

#include "AppConfig.h"

#include "capture/DriveTransport.h"

#include "DriveOAuth.h"
#include "DriveReadWorker.h"
#include "DriveTokenVault.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonDocument>
#include <QEventLoop>
#include <QJsonObject>
#include <QUrl>
#include <QUrlQuery>

namespace {

// The consent page and the drive.file scope stay with the plan that consents.
// The token, folder, and account HTTP moved to DriveHttp (host/DriveHttp.cpp)
// and land asynchronously; this half mints the consent contract, resolves the
// token_ref, refreshes once, and uploads the capture file on a worker.
const char kConsentEndpoint[] = "https://accounts.google.com/o/oauth2/v2/auth";
const char kDriveScope[] = "drive.file";

// The Android OAuth client Kelby registered for the package
// com.kelbyvp.tripplanner, baked in as this build's default. It is a public
// installed-app client id, not a secret, and no client secret exists for it.
// The environment name TP_GOOGLE_DRIVE_CLIENT_ID still wins when it is set.
const char kRegisteredClientId[] =
    "947896979289-nj6bifp5iv3lv3bobrpq5ikm535g8ma0.apps.googleusercontent.com";

// The pending consent record and the token record live in the same secret
// store the target's token_ref names. The pending keys are transient: written
// by consentUrl before the URL returns, read back by acceptRedirect when the
// redirect answers, so the exchange knows which scope to mint the token under.
const char kPendingScopeKey[] = "tripplanner.drive.pending";
const char kPendingVerifierKey[] = "tripplanner.drive.pending.verifier";

} // namespace

DriveUploadTransport::DriveUploadTransport(kvp::auth::ISecretStore &secrets,
                                           int timeoutMs)
    : DriveUploadTransport(secrets, TokenCodec::platform(), timeoutMs)
{
}

DriveUploadTransport::DriveUploadTransport(kvp::auth::ISecretStore &secrets,
                                           const TokenCodec &codec,
                                           int timeoutMs)
    : m_secrets(secrets)
    , m_codec(codec)
    , m_http(timeoutMs)
    , m_timeoutMs(timeoutMs)
    , m_reads(std::make_unique<DriveReadWorker>(
          [this](const DriveBackupTarget &target, bool opened, const QByteArray &multipart,
                 const std::function<void(bool)> &done) {
              deliverRead(target, opened, multipart, done);
          }))
{
}

DriveUploadTransport::~DriveUploadTransport()
{
    // join() on a finished std::thread is defined. QThread::wait() after the
    // worker had already returned was an access violation (null thread data).
    m_reads.reset();
    if (QCoreApplication::instance())
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
}

QString DriveUploadTransport::oauthClientId()
{
#ifdef Q_OS_WIN
    const QString desktopClientId = qEnvironmentVariable("TP_GOOGLE_DRIVE_DESKTOP_CLIENT_ID").trimmed();
    if (!desktopClientId.isEmpty())
        return desktopClientId;
#endif
    const QString fromEnvironment = AppConfig::fromEnvironment().driveClientId;
    return fromEnvironment.isEmpty() ? QLatin1String(kRegisteredClientId)
                                     : fromEnvironment;
}

QString DriveUploadTransport::oauthClientSecret()
{
    return qEnvironmentVariable("TP_GOOGLE_DRIVE_CLIENT_SECRET").trimmed();
}

QString DriveUploadTransport::consentUrl(const QString &scopeId,
                                         const QString &redirectUriOverride)
{
    m_codeVerifier = DriveTokenVault::mintPkceVerifier();
    m_pendingState = DriveTokenVault::mintOAuthConsentToken();
    m_pendingScopeId = scopeId;
    m_secrets.setSecret(QLatin1String(kPendingScopeKey), scopeId);
    m_secrets.setSecret(QLatin1String(kPendingVerifierKey), m_codeVerifier);

    const QString clientId = oauthClientId();
    m_pendingRedirectUri = !redirectUriOverride.trimmed().isEmpty()
        ? redirectUriOverride.trimmed()
        : driveRedirectUri(clientId);

    QUrl url(kConsentEndpoint);
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("client_id"), clientId);
    query.addQueryItem(QStringLiteral("response_type"), QStringLiteral("code"));
    query.addQueryItem(QStringLiteral("scope"), QLatin1String(kDriveScope));
    query.addQueryItem(QStringLiteral("redirect_uri"), m_pendingRedirectUri);
    query.addQueryItem(QStringLiteral("access_type"), QStringLiteral("offline"));
    query.addQueryItem(QStringLiteral("prompt"), QStringLiteral("consent"));
    query.addQueryItem(QStringLiteral("code_challenge"),
                       drivePkceChallenge(m_codeVerifier));
    query.addQueryItem(QStringLiteral("code_challenge_method"),
                       QStringLiteral("S256"));
    query.addQueryItem(QStringLiteral("state"), m_pendingState);
    url.setQuery(query);
    return url.toString();
}

QString DriveUploadTransport::pendingScopeId() const
{
    return m_pendingScopeId;
}

QString DriveUploadTransport::pendingRedirectUri() const
{
    return m_pendingRedirectUri;
}

QString DriveUploadTransport::codeVerifier() const
{
    return m_codeVerifier;
}

QString DriveUploadTransport::pendingState() const
{
    return m_pendingState;
}

void DriveUploadTransport::exchangeCode(
    const QString &code,
    const std::function<void(const QString &accessToken)> &completion,
    const QString &redirectUriOverride)
{
    m_lastState.clear();
    const QString clientId = oauthClientId();
    const QString effectiveRedirect = !redirectUriOverride.trimmed().isEmpty()
        ? redirectUriOverride.trimmed()
        : (!m_pendingRedirectUri.isEmpty() ? m_pendingRedirectUri : driveRedirectUri(clientId));
    m_http.exchangeCode(code, m_codeVerifier, clientId, effectiveRedirect,
                        [this, completion](const DriveParsedToken &parsed) {
                            if (!parsed.ok) {
                                if (m_lastState.isEmpty())
                                    m_lastState = QStringLiteral("token_refused");
                                if (completion)
                                    completion(QString());
                                return;
                            }
                            if (!m_pendingScopeId.isEmpty()) {
                                QString storageError;
                                const QString record = DriveTokenVault::encodeTokenRecord(
                                    parsed.accessToken, parsed.refreshToken,
                                    parsed.expiresIn, parsed.scope, m_codec,
                                    &storageError);
                                if (record.isEmpty()) {
                                    if (m_lastState.isEmpty())
                                        m_lastState = QStringLiteral("token_storage_failed");
                                    if (completion)
                                        completion(QString());
                                    return;
                                }
                                m_secrets.setSecret(
                                    QStringLiteral("tripplanner.drive.token.%1")
                                        .arg(m_pendingScopeId),
                                    record);
                            }
                            if (completion)
                                completion(parsed.accessToken);
                        },
                        oauthClientSecret());
}

void DriveUploadTransport::refresh(
    const QString &scopeId,
    const std::function<void(const QString &accessToken)> &completion)
{
    const QString refreshToken = refreshTokenFor(scopeId);
    if (refreshToken.isEmpty()) {
        if (completion)
            completion(QString());
        return;
    }
    m_lastState.clear();
    m_http.refresh(refreshToken, oauthClientId(),
                   [this, scopeId, completion](const DriveParsedToken &parsed) {
                       if (!parsed.ok) {
                           if (parsed.refusal == QLatin1String("invalid_grant")
                               && m_onGrantRevoked && !scopeId.isEmpty()) {
                               m_onGrantRevoked(scopeId);
                           }
                           if (m_lastState.isEmpty())
                               m_lastState = QStringLiteral("refresh_refused");
                           if (completion)
                               completion(QString());
                           return;
                       }
                       const QString retainedRefresh = parsed.refreshToken.isEmpty()
                           ? refreshTokenFor(scopeId)
                           : parsed.refreshToken;
                       QString storageError;
                       const QString record = DriveTokenVault::encodeTokenRecord(
                           parsed.accessToken, retainedRefresh, parsed.expiresIn,
                           parsed.scope, m_codec, &storageError);
                       if (record.isEmpty()) {
                           if (m_lastState.isEmpty())
                               m_lastState = QStringLiteral("token_storage_failed");
                           if (completion)
                               completion(QString());
                           return;
                       }
                       m_secrets.setSecret(
                           QStringLiteral("tripplanner.drive.token.%1").arg(scopeId),
                           record);
                       if (completion)
                           completion(parsed.accessToken);
                   },
                   oauthClientSecret());
}

void DriveUploadTransport::setScriptEndpoints(const QString &tokenUrl,
                                               const QString &filesUrl,
                                               const QString &aboutUrl)
{
    m_http.setScriptEndpoints(tokenUrl, filesUrl, aboutUrl);
}

void DriveUploadTransport::ensureOwnFolder(
    const QString &accessToken,
    const std::function<void(const QString &folderId)> &completion)
{
    m_http.ensureFolder(accessToken, completion);
}

void DriveUploadTransport::accountLabel(
    const QString &accessToken,
    const std::function<void(const QString &accountId)> &completion)
{
    m_http.accountLabel(accessToken, completion);
}

QString DriveUploadTransport::lastState() const
{
    return m_lastState;
}

bool DriveUploadTransport::decodeStoredRecord(const QString &key,
                                               const QString &encoded,
                                               QJsonObject *record) const
{
    struct Decoded {
        QJsonObject record;
        bool needsMigration{false};
    };
    Decoded decoded;
    if (!DriveTokenVault::decodeTokenRecord(encoded, m_codec, &decoded.record,
                                            &decoded.needsMigration))
        return false;
    if (decoded.needsMigration) {
        const QString plainRefresh =
            decoded.record.value(QStringLiteral("refresh_token")).toString();
        QString sealedRefresh;
        QString error;
        if (!plainRefresh.isEmpty()
            && m_codec.seal(plainRefresh, &sealedRefresh, &error)
            && !sealedRefresh.isEmpty()) {
            QJsonObject wrapped = decoded.record;
            wrapped.insert(QStringLiteral("refresh_token"), sealedRefresh);
            m_secrets.setSecret(
                key, QString::fromUtf8(QJsonDocument(wrapped).toJson(QJsonDocument::Compact)));
        }
    }
    if (record)
        *record = decoded.record;
    return true;
}

QString DriveUploadTransport::refreshTokenFor(const QString &scopeId) const
{
    const QString ref =
        QStringLiteral("tripplanner.drive.token.%1").arg(scopeId);
    const kvp::Result<QString> got = m_secrets.secret(ref);
    if (!got.ok())
        return {};
    // The stored value is a token record; its refresh_token is what a refresh
    // posts. A value that is not a record has nothing to refresh.
    QJsonObject record;
    if (!decodeStoredRecord(ref, got.value(), &record))
        return {};
    return record.value(QStringLiteral("refresh_token")).toString();
}

void DriveUploadTransport::storeGrantedAccess(const QString &accessToken,
                                                int expiresIn)
{
    if (m_pendingScopeId.isEmpty() || accessToken.isEmpty() || expiresIn <= 0)
        return;
    QString error;
    const QString record = DriveTokenVault::encodeTokenRecord(
        accessToken, QString(), expiresIn, QStringLiteral("drive.file"),
        m_codec, &error);
    if (record.isEmpty())
        return;
    m_secrets.setSecret(
        QStringLiteral("tripplanner.drive.token.%1").arg(m_pendingScopeId),
        record);
}

void DriveUploadTransport::setAccessRefresher(
    const std::function<void(const std::function<void(const QString &)> &)> &fn)
{
    m_accessRefresher = fn;
}

void DriveUploadTransport::setOnGrantRevoked(
    const std::function<void(const QString &scopeId)> &fn)
{
    m_onGrantRevoked = fn;
    m_http.m_onGrantRevoked = [this, fn](const QString &scopeId) {
        if (fn)
            fn(scopeId);
        else
            m_lastState = QStringLiteral("grant_revoked");
    };
}

QString DriveUploadTransport::resolveToken(const DriveBackupTarget &target)
{
    if (target.tokenRef.isEmpty())
        return {};
    const kvp::Result<QString> got = m_secrets.secret(target.tokenRef);
    if (!got.ok() || got.value().isEmpty())
        return {};
    // Reject a non-record string: only a token record this build minted is a
    // token. A stray raw string is refused, and never refreshed against.
    QJsonObject record;
    if (!decodeStoredRecord(target.tokenRef, got.value(), &record))
        return {};
    if (!record.contains(QStringLiteral("access_token")))
        return {};
    if (record.contains(QStringLiteral("expires_at"))) {
        const qint64 expiresAt = static_cast<qint64>(
            record.value(QStringLiteral("expires_at")).toDouble());
        if (expiresAt > 0 && QDateTime::currentSecsSinceEpoch() >= expiresAt)
            return {};
    }
    return record.value(QStringLiteral("access_token")).toString();
}

bool DriveUploadTransport::putFile(const DriveBackupTarget &target,
                                   const CaptureRecord &row,
                                   const QByteArray &bytes)
{
    Q_UNUSED(target);
    Q_UNUSED(row);
    Q_UNUSED(bytes);
    // The PR 1 sync stub. Real uploads go through putFileLater; this stays
    // refused so no caller can think a socket was reached. The phone file is
    // never deleted by a failed copy.
    m_lastState.clear();
    m_lastState = QStringLiteral("upload_deferred");
    return false;
}

qint64 DriveUploadTransport::freeBytes(const DriveBackupTarget &target)
{
    Q_UNUSED(target);
    // The PR 1 sync stub. The pass caches free space through refreshFree and
    // the report reads only that cache, so this is never reached by a pass.
    m_lastState.clear();
    return -1;
}

void DriveUploadTransport::queryFreeBytesAsync(
    const DriveBackupTarget &target, const std::function<void(qint64)> &done)
{
    auto askQuota = [this, done](const QString &access) {
        if (access.isEmpty()) {
            if (done)
                done(-1);
            return;
        }
        m_http.storageQuota(access, done);
    };
    if (m_accessRefresher) {
        m_accessRefresher(askQuota);
        return;
    }
    if (target.tokenRef.isEmpty()) {
        if (done)
            done(-1);
        return;
    }
    const QString access = resolveToken(target);
    if (!access.isEmpty()) {
        askQuota(access);
        return;
    }
    refresh(target.scopeId, askQuota);
}

void DriveUploadTransport::deliverRead(const DriveBackupTarget &target, bool opened,
                                       const QByteArray &multipart,
                                       const std::function<void(bool)> &done)
{
    if (m_reads->stopped())
        return;
    if (!opened) {
        m_lastState.clear();
        m_lastState = QStringLiteral("open_failed");
        if (done)
            done(false);
        return;
    }
    uploadMultipart(target, multipart, done);
}

void DriveUploadTransport::uploadMultipart(const DriveBackupTarget &target,
                                           const QByteArray &multipart,
                                           const std::function<void(bool)> &done)
{
    // The file was opened on the worker. Post from this object's own thread:
    // the QNetworkAccessManager is not thread-safe to call from the worker.
    // Android asks Play Services for a current access token. The account
    // picker already granted drive.file, so a later upload gets a token
    // without another screen, and there is no refresh token to post.
    if (m_accessRefresher) {
        m_accessRefresher([this, target, multipart, done](const QString &access) {
            if (access.isEmpty()) {
                m_lastState = QStringLiteral("no_token");
                if (done)
                    done(false);
                return;
            }
            m_http.uploadFileWithStatus(
                access, target.folderId, target.scopeId, multipart,
                [this, target, multipart, done](bool ok, int status, bool invalidGrant) {
                    if (!ok && status == 401 && !invalidGrant && m_accessRefresher) {
                        m_accessRefresher([this, target, multipart, done](const QString &fresh) {
                            if (fresh.isEmpty()) {
                                m_lastState = QStringLiteral("http_error");
                                if (done)
                                    done(false);
                                return;
                            }
                            m_http.uploadFile(
                                fresh, target.folderId, target.scopeId, multipart,
                                [this, done](bool retryOk) {
                                    m_lastState = retryOk ? QStringLiteral("uploaded")
                                                          : QStringLiteral("http_error");
                                    if (done)
                                        done(retryOk);
                                });
                        });
                        return;
                    }
                    m_lastState = ok ? QStringLiteral("uploaded")
                                     : QStringLiteral("http_error");
                    if (done)
                        done(ok);
                });
        });
        return;
    }
    auto fireGrantRevokedIf = [this, target, done, multipart](const QString &access) {
        if (access.isEmpty()) {
            if (done)
                done(false);
            return;
        }
        m_http.uploadFile(access, target.folderId, target.scopeId, multipart,
                          [this, done](bool ok) {
                              m_lastState = ok ? QStringLiteral("uploaded")
                                               : QStringLiteral("http_error");
                              if (done)
                                  done(ok);
                          });
    };
    if (target.tokenRef.isEmpty()) {
        if (done)
            done(false);
        return;
    }
    // One refresh once: if the cached access token is unexpired we try it first
    // (and refresh+retry once on HTTP 401); if expired or absent we refresh up front.
    const QString access = resolveToken(target);
    if (!access.isEmpty()) {
        m_http.uploadFileWithStatus(
            access, target.folderId, target.scopeId, multipart,
            [this, target, multipart, done, fireGrantRevokedIf](
                bool ok, int status, bool invalidGrant) {
                if (!ok && status == 401 && !invalidGrant
                    && !refreshTokenFor(target.scopeId).isEmpty()) {
                    refresh(target.scopeId, [this, done, fireGrantRevokedIf](const QString &fresh) {
                        if (fresh.isEmpty()) {
                            if (m_lastState.isEmpty())
                                m_lastState = QStringLiteral("http_error");
                            if (done)
                                done(false);
                            return;
                        }
                        fireGrantRevokedIf(fresh);
                    });
                    return;
                }
                m_lastState = ok ? QStringLiteral("uploaded")
                                 : QStringLiteral("http_error");
                if (done)
                    done(ok);
            });
        return;
    }
    refresh(target.scopeId, fireGrantRevokedIf);
}

void DriveUploadTransport::putFileLater(
    const DriveBackupTarget &target, const CaptureRecord &row,
    const QString &absolutePath, const std::function<void(bool)> &done)
{
    if (target.folderId.trimmed().isEmpty()) {
        m_lastState.clear();
        if (done)
            done(false);
        return;
    }
    m_reads->enqueue(target, row, absolutePath, done);
}

void DriveUploadTransport::putManifestLater(
    const DriveBackupTarget &target, const QByteArray &manifestBytes,
    const std::function<void(bool)> &done)
{
    if (target.folderId.trimmed().isEmpty() || manifestBytes.isEmpty()) {
        m_lastState.clear();
        if (done)
            done(false);
        return;
    }
    const QByteArray multipart = driveUploadBody(
        QStringLiteral("index.json"), target.folderId, QStringLiteral("application/json"),
        manifestBytes);
    uploadMultipart(target, multipart, done);
}
