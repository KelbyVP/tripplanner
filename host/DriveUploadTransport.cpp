#include "DriveUploadTransport.h"

#include "DriveOAuth.h"

#include <QEventLoop>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>

#include <algorithm>

namespace {

// Google Drive and Google Photos are two different products (product-spec
// 14.6); this endpoint is Drive's. The consent scope below is drive.file and
// only drive.file: the token can reach the app's own files and nothing else.
const char kUploadEndpoint[] =
    "https://www.googleapis.com/upload/drive/v3/files?uploadType=multipart";
const char kAboutEndpoint[] =
    "https://www.googleapis.com/drive/v3/about?fields=storageQuota";
const char kConsentEndpoint[] = "https://accounts.google.com/o/oauth2/v2/auth";
const char kTokenEndpoint[] = "https://oauth2.googleapis.com/token";
const char kDriveScope[] = "drive.file";

// The Drive files API, where the traveler's own backup folder is found and
// made under the same drive.file scope the upload uses.
const char kFilesEndpoint[] = "https://www.googleapis.com/drive/v3/files";
const char kFolderMime[] = "application/vnd.google-apps.folder";
const char kDriveFolderName[] = "Are We There Yet";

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

QString DriveUploadTransport::exchangeCode(const QString &code)
{
    m_lastState.clear();
    const QString clientId = oauthClientId();
    const QByteArray body = driveTokenRequestBody(code, m_codeVerifier, clientId,
                                                  driveRedirectUri(clientId));
    int status = 0;
    const QByteArray payload =
        exchange(QByteArrayLiteral("POST"), QUrl(QLatin1String(kTokenEndpoint)),
                 QString(), QByteArray("application/x-www-form-urlencoded"),
                 body, &status);
    if (status != 200) {
        if (m_lastState.isEmpty())
            m_lastState = QStringLiteral("token_http_%1").arg(status);
        return {};
    }
    const QString token = QJsonDocument::fromJson(payload)
                              .object()
                              .value(QStringLiteral("access_token"))
                              .toString();
    if (token.isEmpty())
        m_lastState = QStringLiteral("token_refused");
    return token;
}

QString DriveUploadTransport::ensureOwnFolder(const QString &accessToken)
{
    // Found before it is made: one folder of the traveler's own, so a second
    // consent never piles up a second one. The query rides drive.file too - a
    // folder this app created is a file this app may see.
    const QString filter = QStringLiteral(
        "name = '%1' and mimeType = '%2' and trashed = false")
        .arg(QLatin1String(kDriveFolderName), QLatin1String(kFolderMime));
    QUrl findUrl{QLatin1String(kFilesEndpoint)};
    findUrl.setQuery(QStringLiteral("q=%1&fields=%2")
                         .arg(QString::fromUtf8(QUrl::toPercentEncoding(filter)),
                              QString::fromUtf8(
                                  QUrl::toPercentEncoding(
                                      QStringLiteral("files(id)")))));
    int status = 0;
    const QByteArray found =
        exchange(QByteArrayLiteral("GET"), findUrl, accessToken,
                 QByteArray(), QByteArray(), &status);
    if (status == 200) {
        const QJsonArray files = QJsonDocument::fromJson(found)
                                     .object()
                                     .value(QStringLiteral("files"))
                                     .toArray();
        if (!files.isEmpty())
            return files.first().toObject()
                .value(QStringLiteral("id")).toString();
    }

    QJsonObject folder;
    folder.insert(QStringLiteral("name"), QLatin1String(kDriveFolderName));
    folder.insert(QStringLiteral("mimeType"), QLatin1String(kFolderMime));
    const QByteArray made =
        exchange(QByteArrayLiteral("POST"), QUrl(QLatin1String(kFilesEndpoint)),
                 accessToken, QByteArray("application/json"),
                 QJsonDocument(folder).toJson(QJsonDocument::Compact), &status);
    const QString id = status == 200 || status == 201
        ? QJsonDocument::fromJson(made)
              .object()
              .value(QStringLiteral("id"))
              .toString()
        : QString();
    if (id.isEmpty() && m_lastState.isEmpty())
        m_lastState = QStringLiteral("folder_http_%1").arg(status);
    return id;
}

QString DriveUploadTransport::accountLabel(const QString &accessToken)
{
    QUrl aboutUrl{QLatin1String(kAboutEndpoint)};
    aboutUrl.setQuery(QStringLiteral("fields=user"));
    int status = 0;
    const QByteArray payload =
        exchange(QByteArrayLiteral("GET"), aboutUrl, accessToken,
                 QByteArray(), QByteArray(), &status);
    if (status != 200)
        return {};
    const QJsonObject user = QJsonDocument::fromJson(payload)
                                 .object()
                                 .value(QStringLiteral("user"))
                                 .toObject();
    const QString name = user.value(QStringLiteral("displayName")).toString();
    if (!name.isEmpty())
        return name;
    return user.value(QStringLiteral("emailAddress")).toString();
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

QByteArray DriveUploadTransport::exchange(const QByteArray &verb, const QUrl &url,
                                          const QString &bearer,
                                          const QByteArray &contentType,
                                          const QByteArray &body, int *status)
{
    QNetworkRequest request(url);
    request.setTransferTimeout(m_timeoutMs);
    if (!bearer.isEmpty())
        request.setRawHeader("Authorization", QByteArray("Bearer ") + bearer.toUtf8());
    if (!contentType.isEmpty())
        request.setHeader(QNetworkRequest::ContentTypeHeader, contentType);

    QNetworkReply *reply = verb == QByteArrayLiteral("GET")
        ? m_nam.get(request)
        : m_nam.post(request, body);

    QEventLoop wait;
    QObject::connect(reply, &QNetworkReply::finished, &wait, &QEventLoop::quit);
    wait.exec();

    if (status)
        *status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QString error = reply->error() == QNetworkReply::NoError
        ? QString() : reply->errorString();
    const QByteArray payload = reply->readAll();
    reply->deleteLater();
    if (!error.isEmpty())
        m_lastState = error;
    return payload;
}

bool DriveUploadTransport::putFile(const DriveBackupTarget &target,
                                   const CaptureRecord &row,
                                   const QByteArray &bytes)
{
    m_lastState.clear();
    const QString token = resolveToken(target);
    if (token.isEmpty()) {
        // A token the store cannot produce means consent never happened.
        // With the registered client baked in, consent is always offerable,
        // so an unsent file is no_token and nothing else.
        m_lastState = QStringLiteral("no_token");
        return false;
    }

    // The file is uploaded under its own name, into the traveler's folder,
    // with the row's own mime type. Nothing consults memories.media.
    QJsonObject metadata;
    metadata.insert(QStringLiteral("name"), QFileInfo(row.path).fileName());
    if (!target.folderId.isEmpty()) {
        metadata.insert(QStringLiteral("parents"),
                        QJsonArray{target.folderId});
    }

    const QByteArray boundary =
        "tripplanner_drive_" + QUuid::createUuid().toByteArray(QUuid::Id128).toHex();
    QByteArray body;
    body += "--" + boundary + "\r\n";
    body += "Content-Type: application/json; charset=UTF-8\r\n\r\n";
    body += QJsonDocument(metadata).toJson(QJsonDocument::Compact);
    body += "\r\n--" + boundary + "\r\n";
    body += "Content-Type: " + row.mime.toUtf8() + "\r\n\r\n";
    body += bytes;
    body += "\r\n--" + boundary + "--\r\n";

    int status = 0;
    exchange(QByteArrayLiteral("POST"), QUrl(QLatin1String(kUploadEndpoint)), token,
             "multipart/related; boundary=" + boundary, body, &status);
    if (status == 200 || status == 201) {
        m_lastState = QStringLiteral("uploaded");
        return true;
    }
    if (m_lastState.isEmpty())
        m_lastState = QStringLiteral("http_%1").arg(status);
    return false;
}

qint64 DriveUploadTransport::freeBytes(const DriveBackupTarget &target)
{
    const QString token = resolveToken(target);
    if (token.isEmpty())
        return -1;

    int status = 0;
    const QByteArray payload = exchange(QByteArrayLiteral("GET"),
                                        QUrl(QLatin1String(kAboutEndpoint)), token,
                                        QByteArray(), QByteArray(), &status);
    if (status != 200)
        return -1;

    const QJsonObject quota = QJsonDocument::fromJson(payload)
                                  .object()
                                  .value(QStringLiteral("storageQuota"))
                                  .toObject();
    // An account without a limit reports usage only; there is no number to
    // decide with, so unknown it is.
    if (!quota.contains(QStringLiteral("limit")))
        return -1;
    bool limitOk = false;
    bool usageOk = false;
    const qint64 limit = quota.value(QStringLiteral("limit")).toString().toLongLong(&limitOk);
    const qint64 usage = quota.value(QStringLiteral("usage")).toString().toLongLong(&usageOk);
    if (!limitOk || !usageOk)
        return -1;
    return limit - usage;
}
