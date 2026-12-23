#include "DriveHttp.h"
#include "DriveOAuth.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>

namespace {

// Google Drive and Google Photos are two different products (product-spec
// 14.6); this endpoint is Drive's. The consent scope below is drive.file and
// only drive.file: the token can reach the app's own files and nothing else.
const char kTokenEndpoint[] = "https://oauth2.googleapis.com/token";
const char kAboutEndpoint[] =
    "https://www.googleapis.com/drive/v3/about?fields=user";

// The Drive files API, where the traveler's own backup folder is found and
// made under the same drive.file scope the upload uses.
const char kFilesEndpoint[] = "https://www.googleapis.com/drive/v3/files";
const char kUploadEndpoint[] = "https://www.googleapis.com/upload/drive/v3/files";
const char kFolderMime[] = "application/vnd.google-apps.folder";
const char kDriveFolderName[] = "Are We There Yet";

} // namespace

DriveHttp::DriveHttp(int timeoutMs)
    : m_timeoutMs(timeoutMs)
    , m_tokenEndpoint(QLatin1String(kTokenEndpoint))
    , m_filesEndpoint(QLatin1String(kFilesEndpoint))
    , m_uploadEndpoint(QLatin1String(kUploadEndpoint))
    , m_aboutEndpoint(QLatin1String(kAboutEndpoint))
{
}

void DriveHttp::setScriptEndpoints(const QString &tokenUrl,
                                   const QString &filesUrl,
                                   const QString &aboutUrl)
{
    m_tokenEndpoint = tokenUrl;
    m_filesEndpoint = filesUrl;
    m_uploadEndpoint = filesUrl;
    m_aboutEndpoint = aboutUrl;
}

DriveHttp::~DriveHttp()
{
    m_dying = true;
    m_handlers.clear();
}

void DriveHttp::exchangeCode(const QString &code, const QString &verifier,
                             const QString &clientId,
                             const QString &redirectUri,
                             const std::function<void(const DriveParsedToken &)> &completion,
                             const QString &clientSecret)
{
    const QUrl url(m_tokenEndpoint);
    QNetworkRequest request(url);
    request.setTransferTimeout(m_timeoutMs);
    request.setHeader(QNetworkRequest::ContentTypeHeader,
                      QByteArrayLiteral("application/x-www-form-urlencoded"));
    const QByteArray body =
        driveTokenRequestBody(code, verifier, clientId, redirectUri, clientSecret);

    QNetworkReply *reply = m_nam.post(request, body);
    const QString id = QStringLiteral("t%1").arg(++m_nextId);
    m_handlers.insert(id, [completion](QNetworkReply *r) {
        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        // The exchange answer parses as a token response with refresh=false:
        // a missing or wider scope is refused here, on the only production
        // code-exchange path, not just in the pure parser's tests.
        const DriveParsedToken parsed = status == 200
            ? driveParseTokenResponse(r->readAll(), /*refresh=*/false)
            : DriveParsedToken{};
        if (completion)
            completion(parsed);
        r->deleteLater();
    });
    QObject::connect(reply, &QNetworkReply::finished, &m_nam,
                     [this, id, reply]() { onReplyFinished(id, reply); });
}

void DriveHttp::ensureFolder(const QString &accessToken,
                             const std::function<void(const QString &)> &completion)
{
    const QString filter = QStringLiteral(
        "name = '%1' and mimeType = '%2' and trashed = false")
        .arg(QLatin1String(kDriveFolderName), QLatin1String(kFolderMime));
    QUrl findUrl{m_filesEndpoint};
    findUrl.setQuery(QStringLiteral("q=%1&fields=%2")
                         .arg(QString::fromUtf8(QUrl::toPercentEncoding(filter)),
                              QString::fromUtf8(QUrl::toPercentEncoding(
                                  QStringLiteral("files(id)")))));

    QNetworkRequest findReq(findUrl);
    findReq.setTransferTimeout(m_timeoutMs);
    findReq.setRawHeader("Authorization",
                         QByteArray("Bearer ") + accessToken.toUtf8());
    QNetworkReply *findReply = m_nam.get(findReq);
    const QString findId = QStringLiteral("f%1").arg(++m_nextId);
    const QString bearer = QByteArray("Bearer ") + accessToken.toUtf8();
    const auto doFind = [this, completion, findUrl, bearer](QNetworkReply *reply) {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 200) {
            const QJsonArray files = QJsonDocument::fromJson(reply->readAll())
                                         .object()
                                         .value(QStringLiteral("files"))
                                         .toArray();
            if (!files.isEmpty()) {
                const QString found = files.first().toObject()
                    .value(QStringLiteral("id")).toString();
                if (completion)
                    completion(found);
                reply->deleteLater();
                return;
            }
        }
        reply->deleteLater();

        // No folder found: make one under the same drive.file scope.
        QJsonObject folder;
        folder.insert(QStringLiteral("name"), QLatin1String(kDriveFolderName));
        folder.insert(QStringLiteral("mimeType"), QLatin1String(kFolderMime));
        QNetworkRequest makeReq{QUrl(m_filesEndpoint)};
        makeReq.setTransferTimeout(m_timeoutMs);
        makeReq.setHeader(QNetworkRequest::ContentTypeHeader,
                          QStringLiteral("application/json"));
        makeReq.setRawHeader("Authorization", bearer.toUtf8());
        QNetworkReply *make = m_nam.post(makeReq,
            QJsonDocument(folder).toJson(QJsonDocument::Compact));
        const QString makeId = QStringLiteral("f%1").arg(++m_nextId);
        m_handlers.insert(makeId, [completion](QNetworkReply *r) {
            const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QString id = status == 200 || status == 201
                ? QJsonDocument::fromJson(r->readAll())
                      .object()
                      .value(QStringLiteral("id"))
                      .toString()
                : QString();
            if (completion)
                completion(id);
            r->deleteLater();
        });
        QObject::connect(make, &QNetworkReply::finished, &m_nam,
                         [this, makeId, make]() { onReplyFinished(makeId, make); });
    };
    m_handlers.insert(findId, std::move(doFind));
    QObject::connect(findReply, &QNetworkReply::finished, &m_nam,
                     [this, findId, findReply]() { onReplyFinished(findId, findReply); });
}

void DriveHttp::accountLabel(const QString &accessToken,
                             const std::function<void(const QString &)> &completion)
{
    QUrl aboutUrl{m_aboutEndpoint};
    aboutUrl.setQuery(QStringLiteral("fields=user"));
    QNetworkRequest request(aboutUrl);
    request.setTransferTimeout(m_timeoutMs);
    request.setRawHeader("Authorization",
                         QByteArray("Bearer ") + accessToken.toUtf8());

    QNetworkReply *reply = m_nam.get(request);
    const QString id = QStringLiteral("a%1").arg(++m_nextId);
    m_handlers.insert(id, [completion](QNetworkReply *r) {
        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QString account;
        if (status == 200) {
            const QJsonObject user = QJsonDocument::fromJson(r->readAll())
                                         .object()
                                         .value(QStringLiteral("user"))
                                         .toObject();
            account = user.value(QStringLiteral("displayName")).toString();
            if (account.isEmpty())
                account = user.value(QStringLiteral("emailAddress")).toString();
        }
        if (completion)
            completion(account);
        r->deleteLater();
    });
    QObject::connect(reply, &QNetworkReply::finished, &m_nam,
                     [this, id, reply]() { onReplyFinished(id, reply); });
}


void DriveHttp::storageQuota(const QString &accessToken,
                             const std::function<void(qint64)> &completion)
{
    QUrl aboutUrl{m_aboutEndpoint};
    aboutUrl.setQuery(QStringLiteral("fields=storageQuota"));
    QNetworkRequest request(aboutUrl);
    request.setTransferTimeout(m_timeoutMs);
    request.setRawHeader("Authorization",
                         QByteArray("Bearer ") + accessToken.toUtf8());

    QNetworkReply *reply = m_nam.get(request);
    const QString id = QStringLiteral("q%1").arg(++m_nextId);
    m_handlers.insert(id, [completion](QNetworkReply *r) {
        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        qint64 freeBytes = -1;
        if (status == 200) {
            const QJsonObject quota = QJsonDocument::fromJson(r->readAll())
                                          .object()
                                          .value(QStringLiteral("storageQuota"))
                                          .toObject();
            auto parseInt64 = [](const QJsonValue &v, bool *okOut) -> qint64 {
                if (v.isString())
                    return v.toString().toLongLong(okOut);
                if (v.isDouble()) {
                    *okOut = true;
                    return static_cast<qint64>(v.toDouble());
                }
                *okOut = false;
                return -1;
            };
            bool hasLimit = false;
            bool hasUsage = false;
            const qint64 limit = parseInt64(quota.value(QStringLiteral("limit")), &hasLimit);
            const qint64 usage = parseInt64(quota.value(QStringLiteral("usage")), &hasUsage);
            if (hasLimit && limit > 0) {
                const qint64 used = hasUsage && usage > 0 ? usage : 0;
                freeBytes = std::max<qint64>(0, limit - used);
            }
        }
        if (completion)
            completion(freeBytes);
        r->deleteLater();
    });
    QObject::connect(reply, &QNetworkReply::finished, &m_nam,
                     [this, id, reply]() { onReplyFinished(id, reply); });
}

void DriveHttp::refresh(const QString &refreshToken, const QString &clientId,
                        const std::function<void(const DriveParsedToken &)> &completion,
                        const QString &clientSecret)
{
    QNetworkRequest request{QUrl(m_tokenEndpoint)};
    request.setTransferTimeout(m_timeoutMs);
    request.setHeader(QNetworkRequest::ContentTypeHeader,
                      QByteArrayLiteral("application/x-www-form-urlencoded"));
    const QByteArray body = driveRefreshRequestBody(refreshToken, clientId, clientSecret);

    QNetworkReply *reply = m_nam.post(request, body);
    const QString id = QStringLiteral("r%1").arg(++m_nextId);
    m_handlers.insert(id, [completion](QNetworkReply *r) {
        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray raw = r->readAll();
        DriveParsedToken parsed;
        if (status == 200) {
            parsed = driveParseTokenResponse(raw, /*refresh=*/true);
        } else {
            const QString err = QJsonDocument::fromJson(raw)
                                    .object()
                                    .value(QStringLiteral("error"))
                                    .toString();
            if (!err.isEmpty())
                parsed.refusal = err;
        }
        if (completion)
            completion(parsed);
        r->deleteLater();
    });
    QObject::connect(reply, &QNetworkReply::finished, &m_nam,
                     [this, id, reply]() { onReplyFinished(id, reply); });
}

void DriveHttp::uploadFile(const QString &accessToken, const QString &folderId,
                           const QString &scopeId, const QByteArray &multipart,
                           const std::function<void(bool)> &done)
{
    uploadFileWithStatus(accessToken, folderId, scopeId, multipart,
                         [done](bool ok, int, bool) {
                             if (done)
                                 done(ok);
                         });
}

void DriveHttp::uploadFileWithStatus(
    const QString &accessToken, const QString &folderId,
    const QString &scopeId, const QByteArray &multipart,
    const std::function<void(bool, int, bool)> &done)
{
    Q_UNUSED(folderId);
    QUrl url{m_uploadEndpoint};
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("uploadType"), QStringLiteral("multipart"));
    query.addQueryItem(QStringLiteral("fields"), QStringLiteral("id"));
    url.setQuery(query);
    QNetworkRequest request(url);
    request.setTransferTimeout(m_timeoutMs);
    request.setRawHeader("Authorization", QByteArray("Bearer ") + accessToken.toUtf8());
    request.setHeader(QNetworkRequest::ContentTypeHeader,
                      QStringLiteral("multipart/related; boundary=")
                          + QString::fromLatin1(driveUploadBoundary()));

    QNetworkReply *reply = m_nam.post(request, multipart);
    const QString id = QStringLiteral("u%1").arg(++m_nextId);
    const QString scope = scopeId;
    m_handlers.insert(id, [this, done, scope](QNetworkReply *r) {
        const int status = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool ok = status == 200 || status == 201;
        bool invalidGrant = false;
        // An invalid_grant means the refresh token is no longer any good: the
        // scope that owned it must be cleared, and the transport tells the
        // caller through onGrantRevoked - it never reaches into the plan.
        if (!ok) {
            const QByteArray body = r->readAll();
            const QString error = QJsonDocument::fromJson(body)
                                      .object()
                                      .value(QStringLiteral("error"))
                                      .toString();
            if (error == QLatin1String("invalid_grant")) {
                invalidGrant = true;
                if (m_onGrantRevoked && !scope.isEmpty())
                    m_onGrantRevoked(scope);
            }
        }
        if (done)
            done(ok, status, invalidGrant);
        r->deleteLater();
    });
    QObject::connect(reply, &QNetworkReply::finished, &m_nam,
                     [this, id, reply]() { onReplyFinished(id, reply); });
}

void DriveHttp::onReplyFinished(const QString &id, QNetworkReply *reply)
{
    const auto handler = m_handlers.take(id);
    if (m_dying || !handler) {
        reply->deleteLater();
        return;
    }
    handler(reply);
}
