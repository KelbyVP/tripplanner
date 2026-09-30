#include "DriveUploadTransport.h"

#include <QEventLoop>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>

namespace {

// Google Drive and Google Photos are two different products (product-spec
// 14.6); this endpoint is Drive's. The consent scope below is drive.file and
// only drive.file: the token can reach the app's own files and nothing else.
const char kUploadEndpoint[] =
    "https://www.googleapis.com/upload/drive/v3/files?uploadType=multipart";
const char kAboutEndpoint[] =
    "https://www.googleapis.com/drive/v3/about?fields=storageQuota";
const char kConsentEndpoint[] = "https://accounts.google.com/o/oauth2/v2/auth";
const char kDriveScope[] = "drive.file";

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
    // Never invented. A build without TP_GOOGLE_DRIVE_CLIENT_ID in its
    // environment has no client id, and the result says so.
    return qEnvironmentVariable("TP_GOOGLE_DRIVE_CLIENT_ID");
}

QString DriveUploadTransport::consentUrl()
{
    const QString clientId = oauthClientId();
    if (clientId.isEmpty()) {
        m_lastState = QStringLiteral("CLIENT_ID_ABSENT");
        return {};
    }
    QUrl url(kConsentEndpoint);
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("client_id"), clientId);
    query.addQueryItem(QStringLiteral("response_type"), QStringLiteral("code"));
    query.addQueryItem(QStringLiteral("scope"), QLatin1String(kDriveScope));
    query.addQueryItem(QStringLiteral("access_type"), QStringLiteral("offline"));
    query.addQueryItem(QStringLiteral("prompt"), QStringLiteral("consent"));
    url.setQuery(query);
    return url.toString();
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
        // With no client id in the environment either, the honest result is
        // CLIENT_ID_ABSENT - no id was invented to get past it.
        m_lastState = oauthClientId().isEmpty()
            ? QStringLiteral("CLIENT_ID_ABSENT")
            : QStringLiteral("no_token");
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
