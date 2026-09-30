#include "DriveOAuth.h"

#include <QCryptographicHash>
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
