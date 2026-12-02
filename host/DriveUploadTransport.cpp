#include "DriveUploadTransport.h"

#include "AppConfig.h"

#include "capture/DriveTransport.h"

#include "DriveOAuth.h"

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QEventLoop>
#include <QJsonObject>
#include <QList>
#include <QMutex>
#include <QRandomGenerator>
#include <QThread>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>
#include <QWaitCondition>

#include <thread>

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

// RFC 7636 4.1: a code_verifier of 43 to 128 characters from the unreserved
// set. 256 bits of entropy base64url'd, padding omitted, lands mid-range.
QString mintPkceVerifier()
{
    quint32 raw[8];
    QRandomGenerator::system()->fillRange(raw);
    return QString::fromLatin1(
        QByteArray(reinterpret_cast<const char *>(raw), sizeof(raw))
            .toBase64(QByteArray::Base64UrlEncoding
                      | QByteArray::OmitTrailingEquals));
}

// The consent state: one opaque token Google must echo back verbatim, so the
// redirect parse can refuse an answer that is not the answer to this consent.
QString mintOAuthConsentToken()
{
    return QUuid::createUuid().toString(QUuid::Id128);
}

// The token record: what a consent exchange (or a refresh) stores under the
// scope's token_ref. It is a JSON record so resolveToken can refuse a value
// that is not a record (a stray string is not a token we minted).
QString encodeTokenRecord(const QString &access, const QString &refresh,
                          int expiresIn, const QString &scope)
{
    QJsonObject record;
    record.insert(QStringLiteral("access_token"), access);
    record.insert(QStringLiteral("refresh_token"), refresh);
    record.insert(QStringLiteral("expires_in"), expiresIn);
    record.insert(QStringLiteral("scope"), scope);
    return QString::fromUtf8(QJsonDocument(record).toJson(QJsonDocument::Compact));
}

struct DriveReadJob {
    DriveBackupTarget target;
    CaptureRecord row;
    QString absolutePath;
    std::function<void(bool)> done;
};

} // namespace

struct DriveReadQueue {
    QMutex mutex;
    QWaitCondition proceed;
    QList<DriveReadJob> jobs;
    bool reading{false};
    bool stop{false};
    bool delivered{false};
    std::thread thread;
};

DriveUploadTransport::DriveUploadTransport(kvp::auth::ISecretStore &secrets,
                                           int timeoutMs)
    : m_secrets(secrets)
    , m_http(timeoutMs)
    , m_timeoutMs(timeoutMs)
    , m_reads(std::make_unique<DriveReadQueue>())
{
}

DriveUploadTransport::~DriveUploadTransport()
{
    {
        QMutexLocker lock(&m_reads->mutex);
        m_reads->stop = true;
        m_reads->jobs.clear();
        m_reads->delivered = true;
        m_reads->proceed.wakeAll();
    }
    // join() on a finished std::thread is defined. QThread::wait() after the
    // worker had already returned was an access violation (null thread data).
    if (m_reads->thread.joinable())
        m_reads->thread.join();
    if (QCoreApplication::instance())
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
}

QString DriveUploadTransport::oauthClientId()
{
    // The environment still wins when it names a client. Unset, the build
    // consents as the registered Android client above - a public id, so
    // baking it in invents no secret.
    const QString fromEnvironment = AppConfig::fromEnvironment().driveClientId;
    return fromEnvironment.isEmpty() ? QLatin1String(kRegisteredClientId)
                                     : fromEnvironment;
}

QString DriveUploadTransport::consentUrl(const QString &scopeId)
{
    m_codeVerifier = mintPkceVerifier();
    m_pendingState = mintOAuthConsentToken();
    m_pendingScopeId = scopeId;
    // Persist the pending consent before the URL returns, on every platform.
    // The redirect that answers later reads the scope and verifier back from
    // the store, so the exchange stores the token under this scope's ref.
    m_secrets.setSecret(QLatin1String(kPendingScopeKey), scopeId);
    m_secrets.setSecret(QLatin1String(kPendingVerifierKey), m_codeVerifier);

    const QString clientId = oauthClientId();
    QUrl url(kConsentEndpoint);
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("client_id"), clientId);
    query.addQueryItem(QStringLiteral("response_type"), QStringLiteral("code"));
    query.addQueryItem(QStringLiteral("scope"), QLatin1String(kDriveScope));
    query.addQueryItem(QStringLiteral("redirect_uri"),
                       driveRedirectUri(clientId));
    query.addQueryItem(QStringLiteral("access_type"), QStringLiteral("offline"));
    query.addQueryItem(QStringLiteral("prompt"), QStringLiteral("consent"));
    // PKCE, S256 only: the challenge is the hash of the verifier this consent
    // minted, and the exchange posts that verifier. No client secret rides
    // anywhere - an installed app has none to give.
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
    const std::function<void(const QString &accessToken)> &completion)
{
    m_lastState.clear();
    const QString clientId = oauthClientId();
    // The exchange is asynchronous: the call returns before the reply, and the
    // completion runs from DriveHttp's finished slot - never from a nested
    // event loop. A refused exchange names itself in lastState.
    m_http.exchangeCode(code, m_codeVerifier, clientId,
                        driveRedirectUri(clientId),
                        [this, completion](const DriveParsedToken &parsed) {
                            if (!parsed.ok) {
                                // A refused exchange names itself in lastState
                                // and completes with no token.
                                if (m_lastState.isEmpty())
                                    m_lastState = QStringLiteral("token_refused");
                                if (completion)
                                    completion(QString());
                                return;
                            }
                            // A consented exchange mints the refresh token and
                            // the token record: what is stored is the record
                            // resolveToken and refreshTokenFor read back, so
                            // the token survives its access expiry.
                            if (!m_pendingScopeId.isEmpty())
                                m_secrets.setSecret(
                                    QStringLiteral("tripplanner.drive.token.%1")
                                        .arg(m_pendingScopeId),
                                    encodeTokenRecord(
                                        parsed.accessToken, parsed.refreshToken,
                                        parsed.expiresIn, parsed.scope));
                            if (completion)
                                completion(parsed.accessToken);
                        });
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
                           if (m_lastState.isEmpty())
                               m_lastState = QStringLiteral("refresh_refused");
                           if (completion)
                               completion(QString());
                           return;
                       }
                       // Store the refreshed record back under the scope ref.
                       m_secrets.setSecret(
                           QStringLiteral("tripplanner.drive.token.%1").arg(scopeId),
                           encodeTokenRecord(parsed.accessToken,
                                             parsed.refreshToken.isEmpty()
                                                 ? refreshTokenFor(scopeId)
                                                 : parsed.refreshToken,
                                             parsed.expiresIn, parsed.scope));
                       if (completion)
                           completion(parsed.accessToken);
                   });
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

QString DriveUploadTransport::refreshTokenFor(const QString &scopeId) const
{
    const QString ref =
        QStringLiteral("tripplanner.drive.token.%1").arg(scopeId);
    const kvp::Result<QString> got = m_secrets.secret(ref);
    if (!got.ok())
        return {};
    // The stored value is a token record; its refresh_token is what a refresh
    // posts. A value that is not a record has nothing to refresh.
    const QJsonObject record = QJsonDocument::fromJson(got.value().toUtf8()).object();
    return record.value(QStringLiteral("refresh_token")).toString();
}

void DriveUploadTransport::storeGrantedAccess(const QString &accessToken,
                                                int expiresIn)
{
    if (m_pendingScopeId.isEmpty() || accessToken.isEmpty() || expiresIn <= 0)
        return;
    m_secrets.setSecret(
        QStringLiteral("tripplanner.drive.token.%1").arg(m_pendingScopeId),
        encodeTokenRecord(accessToken, QString(), expiresIn,
                          QStringLiteral("drive.file")));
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
    const QJsonObject record =
        QJsonDocument::fromJson(got.value().toUtf8()).object();
    if (!record.contains(QStringLiteral("access_token")))
        return {};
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

void DriveUploadTransport::deliverRead(const DriveBackupTarget &target, bool opened,
                                       const QByteArray &multipart,
                                       const std::function<void(bool)> &done)
{
    if (m_reads->stop)
        return;
    if (!opened) {
        m_lastState.clear();
        m_lastState = QStringLiteral("open_failed");
        if (done)
            done(false);
        return;
    }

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
            m_http.uploadFile(access, target.folderId, target.scopeId, multipart,
                              [this, done](bool ok) {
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
    // One refresh once: if the cached access token is a record we resolve it;
    // otherwise we refresh and parse with refresh=true (missing scope legal).
    const QString access = resolveToken(target);
    if (!access.isEmpty()) {
        m_http.uploadFile(access, target.folderId, target.scopeId, multipart,
                          [this, done](bool ok) {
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
    DriveReadJob job;
    job.target = target;
    job.row = row;
    job.absolutePath = absolutePath;
    job.done = done;
    bool start = false;
    {
        QMutexLocker lock(&m_reads->mutex);
        if (m_reads->stop)
            return;
        m_reads->jobs.append(std::move(job));
        start = !m_reads->reading;
        if (start)
            m_reads->reading = true;
    }
    if (!start)
        return;

    // The previous reader has left readLoop (reading is false only after that
    // return). join the finished thread before replacing it.
    if (m_reads->thread.joinable())
        m_reads->thread.join();
    m_reads->thread = std::thread([this]() { readLoop(); });
}

void DriveUploadTransport::readLoop()
{
    for (;;) {
        DriveReadJob job;
        {
            QMutexLocker lock(&m_reads->mutex);
            if (m_reads->stop || m_reads->jobs.isEmpty()) {
                m_reads->reading = false;
                return;
            }
            job = m_reads->jobs.takeFirst();
            m_reads->delivered = false;
        }

        bool opened = false;
        QByteArray multipart;
        QFile file(job.absolutePath);
        if (file.open(QIODevice::ReadOnly)) {
            const QByteArray bytes = file.readAll();
            opened = true;
            multipart = driveUploadBody(QFileInfo(job.absolutePath).fileName(),
                                        job.target.folderId, job.row.mime, bytes);
        }

        const DriveBackupTarget target = job.target;
        const std::function<void(bool)> done = job.done;
        QCoreApplication *app = QCoreApplication::instance();
        if (!app) {
            if (done)
                done(false);
            QMutexLocker mark(&m_reads->mutex);
            m_reads->delivered = true;
        } else {
            QMetaObject::invokeMethod(
                app,
                [this, target, opened, multipart, done]() {
                    // Destruction sets stop and joins this worker before it
                    // drains the queue. The upload belongs to a live transport.
                    {
                        QMutexLocker lock(&m_reads->mutex);
                        if (m_reads->stop) {
                            m_reads->delivered = true;
                            m_reads->proceed.wakeAll();
                            return;
                        }
                    }
                    deliverRead(target, opened, multipart, done);
                    QMutexLocker lock(&m_reads->mutex);
                    m_reads->delivered = true;
                    m_reads->proceed.wakeAll();
                },
                Qt::QueuedConnection);
        }
        QMutexLocker lock(&m_reads->mutex);
        while (!m_reads->delivered && !m_reads->stop)
            m_reads->proceed.wait(&m_reads->mutex);
    }
}
