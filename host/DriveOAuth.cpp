#include "DriveOAuth.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QStringList>
#include <QUrl>
#include <QUrlQuery>

#include <algorithm>

namespace {

// Google's installed-app convention: the redirect scheme is the client id
// reversed, and the path is the one the Android manifest's VIEW intent-filter
// answers. One spelling, shared by the consent URL and by the redirect parse.
const char kRedirectPath[] = ":/oauth2redirect";

} // namespace

QByteArray driveUploadBoundary()
{
    return QByteArrayLiteral("tp_drive_upload_boundary");
}

QString drivePkceChallenge(const QString &codeVerifier)
{
    const QByteArray digest =
        QCryptographicHash::hash(codeVerifier.toUtf8(),
                                 QCryptographicHash::Sha256);
    return QString::fromLatin1(
        digest.toBase64(QByteArray::Base64UrlEncoding
                        | QByteArray::OmitTrailingEquals));
}

QString driveRedirectUri(const QString &clientId)
{
    QStringList labels = clientId.split(QLatin1Char('.'));
    std::reverse(labels.begin(), labels.end());
    return labels.join(QLatin1Char('.')) + QLatin1String(kRedirectPath);
}

DriveRedirectDecision driveParseRedirect(const QString &url,
                                         const QString &expectedState)
{
    DriveRedirectDecision decision;
    const QUrlQuery query{QUrl(url)};

    // The state check comes first: an answer that is not the answer to this
    // consent is refused with its code unread, whoever sent it. Only then is
    // an error answer the traveler's own no, named as Google named it.
    // FullyDecoded: Google returns the code percent-encoded - 4%2F... - and
    // the exchange posts the code itself, not its encoding.
    if (query.queryItemValue(QStringLiteral("state"), QUrl::FullyDecoded)
        != expectedState) {
        decision.refusal = QStringLiteral("state_mismatch");
        return decision;
    }
    const QString error =
        query.queryItemValue(QStringLiteral("error"), QUrl::FullyDecoded);
    if (!error.isEmpty()) {
        decision.refusal = error;
        return decision;
    }
    const QString code =
        query.queryItemValue(QStringLiteral("code"), QUrl::FullyDecoded);
    if (code.isEmpty()) {
        decision.refusal = QStringLiteral("no_code");
        return decision;
    }
    decision.ok = true;
    decision.code = code;
    return decision;
}

QByteArray driveTokenRequestBody(const QString &code,
                                 const QString &codeVerifier,
                                 const QString &clientId,
                                 const QString &redirectUri)
{
    QUrlQuery form;
    form.addQueryItem(QStringLiteral("grant_type"),
                      QStringLiteral("authorization_code"));
    form.addQueryItem(QStringLiteral("client_id"), clientId);
    form.addQueryItem(QStringLiteral("redirect_uri"), redirectUri);
    form.addQueryItem(QStringLiteral("code"), code);
    form.addQueryItem(QStringLiteral("code_verifier"), codeVerifier);
    return form.query(QUrl::FullyEncoded).toUtf8();
}

QByteArray driveRefreshRequestBody(const QString &refreshToken,
                                   const QString &clientId)
{
    QUrlQuery form;
    form.addQueryItem(QStringLiteral("grant_type"),
                      QStringLiteral("refresh_token"));
    form.addQueryItem(QStringLiteral("client_id"), clientId);
    form.addQueryItem(QStringLiteral("refresh_token"), refreshToken);
    return form.query(QUrl::FullyEncoded).toUtf8();
}

QByteArray driveUploadBody(const QString &fileName, const QString &folderId,
                           const QString &mime, const QByteArray &bytes)
{
    QByteArray body;
    const QByteArray dash = QByteArrayLiteral("--");
    const QByteArray crlf = QByteArrayLiteral("\r\n");

    QJsonObject metadataObj{
        {QStringLiteral("name"), fileName},
    };
    if (!folderId.trimmed().isEmpty())
        metadataObj.insert(QStringLiteral("parents"), QJsonArray{folderId});
    const QByteArray metadata =
        QJsonDocument(metadataObj).toJson(QJsonDocument::Compact);

    body += dash + driveUploadBoundary() + crlf;
    body += QByteArrayLiteral("Content-Type: application/json; charset=UTF-8\r\n\r\n");
    body += metadata + crlf + crlf;

    body += dash + driveUploadBoundary() + crlf;
    body += QByteArrayLiteral("Content-Type: ") + mime.toUtf8() + crlf;
    body += QByteArrayLiteral("Content-Transfer-Encoding: binary\r\n\r\n");
    body += bytes + crlf;

    body += dash + driveUploadBoundary() + QByteArrayLiteral("--") + crlf;
    return body;
}

DriveParsedToken driveParseTokenResponse(const QByteArray &json, bool refresh)
{
    const QJsonObject obj = QJsonDocument::fromJson(json).object();
    DriveParsedToken parsed;

    const QString access = obj.value(QStringLiteral("access_token")).toString();
    if (access.isEmpty()) {
        parsed.refusal = QStringLiteral("no_access_token");
        return parsed;
    }
    const QJsonValue expires = obj.value(QStringLiteral("expires_in"));
    if (!expires.isDouble() || expires.toInt() <= 0) {
        parsed.refusal = QStringLiteral("bad_expires_in");
        return parsed;
    }
    if (obj.value(QStringLiteral("token_type")).toString()
        != QLatin1String("Bearer")) {
        parsed.refusal = QStringLiteral("bad_token_type");
        return parsed;
    }
    const QString scope = obj.value(QStringLiteral("scope")).toString();
    const bool shortForm = scope == QLatin1String("drive.file");
    const bool fullForm =
        scope == QLatin1String("https://www.googleapis.com/auth/drive.file");
    if (!shortForm && !fullForm) {
        if (!scope.isEmpty() || !refresh) {
            parsed.refusal = QStringLiteral("bad_scope");
            return parsed;
        }
        // Missing scope is accepted only on a refresh, which kept the
        // consent's drive.file scope.
    }

    parsed.ok = true;
    parsed.accessToken = access;
    parsed.refreshToken = obj.value(QStringLiteral("refresh_token")).toString();
    parsed.expiresIn = expires.toInt();
    parsed.scope = scope;
    return parsed;
}
