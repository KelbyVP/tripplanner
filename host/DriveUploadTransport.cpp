#include "DriveUploadTransport.h"

#include "DriveOAuth.h"

#include <QRandomGenerator>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>

namespace {

// The consent page and the drive.file scope stay with the plan that consents.
// The token, folder, and account HTTP moved to DriveHttp (host/DriveHttp.cpp)
// and land asynchronously; this half mints the consent contract and resolves
// the token_ref. The upload itself is deferred to a later PR: putFile returns
// false and freeBytes returns -1, and neither reaches for a socket.
const char kConsentEndpoint[] = "https://accounts.google.com/o/oauth2/v2/auth";
const char kDriveScope[] = "drive.file";

// The Android OAuth client Kelby registered for the package
// com.kelbyvp.tripplanner, baked in as this build's default. It is a public
// installed-app client id, not a secret, and no client secret exists for it.
// The environment name TP_GOOGLE_DRIVE_CLIENT_ID still wins when it is set.
const char kRegisteredClientId[] =
    "947896979289-nj6bifp5iv3lv3bobrpq5ikm535g8ma0.apps.googleusercontent.com";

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
QString mintConsentState()
{
    return QUuid::createUuid().toString(QUuid::Id128);
}

} // namespace

DriveUploadTransport::DriveUploadTransport(const kvp::auth::ISecretStore &secrets,
                                           int timeoutMs)
    : m_secrets(secrets)
    , m_http(timeoutMs)
    , m_timeoutMs(timeoutMs)
{
}

DriveUploadTransport::~DriveUploadTransport() = default;

QString DriveUploadTransport::oauthClientId()
{
    // The environment still wins when it names a client. Unset, the build
    // consents as the registered Android client above - a public id, so
    // baking it in invents no secret.
    const QString fromEnvironment = qEnvironmentVariable("TP_GOOGLE_DRIVE_CLIENT_ID");
    return fromEnvironment.isEmpty() ? QLatin1String(kRegisteredClientId)
                                     : fromEnvironment;
}

QString DriveUploadTransport::consentUrl()
{
    m_codeVerifier = mintPkceVerifier();
    m_pendingState = mintConsentState();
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
                        [this, completion](const QString &token) {
                            if (token.isEmpty() && m_lastState.isEmpty())
                                m_lastState = QStringLiteral("token_refused");
                            if (completion)
                                completion(token);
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

QString DriveUploadTransport::resolveToken(const DriveBackupTarget &target) const
{
    if (target.tokenRef.isEmpty())
        return {};
    const kvp::Result<QString> got = m_secrets.secret(target.tokenRef);
    return got.ok() ? got.value() : QString();
}

bool DriveUploadTransport::putFile(const DriveBackupTarget &target,
                                   const CaptureRecord &row,
                                   const QByteArray &bytes)
{
    Q_UNUSED(target);
    Q_UNUSED(row);
    Q_UNUSED(bytes);
    // The asynchronous upload is a later PR. Until it lands, the wire
    // refuses: nothing reaches for a socket, and the plan records `failed`
    // while the phone keeps the file. The phone file is never deleted by a
    // failed copy.
    m_lastState.clear();
    m_lastState = QStringLiteral("upload_deferred");
    return false;
}

qint64 DriveUploadTransport::freeBytes(const DriveBackupTarget &target)
{
    Q_UNUSED(target);
    // Unknown space decides nothing: a report without a number cannot mark a
    // row pending_too_large. Deferred with the upload - no socket is reached.
    m_lastState.clear();
    return -1;
}
