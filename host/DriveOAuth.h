#pragma once

#include <QByteArray>
#include <QString>

/// The pure half of the Drive OAuth wire. Nothing here touches a socket:
/// these are the pieces the consent URL is built from and the redirect is
/// decided with, kept free functions so the tests stay plain and so the
/// sign-in and the transport share one spelling of each contract. The HTTP
/// itself stays in DriveUploadTransport, inside TripPlannerNetwork.
///
/// The flow is PKCE (RFC 7636) with no client secret, the way an installed
/// app consents: the consent URL carries a code_challenge that is
/// BASE64URL(SHA256(ASCII(code_verifier))) with the padding omitted and the
/// method named S256; the redirect returns an authorization code; the
/// exchange posts the verifier the challenge was made from.

/// The S256 PKCE challenge for `codeVerifier`.
QString drivePkceChallenge(const QString &codeVerifier);

/// The redirect_uri for `clientId`: the id reversed, per Google's
/// installed-app convention, plus the /oauth2redirect path the Android
/// manifest's VIEW intent-filter answers.
QString driveRedirectUri(const QString &clientId);

/// What a redirect answer decided. `ok` carries the authorization code;
/// every refusal names itself in `refusal` and leaves `code` empty - a
/// mismatched state is refused with the code unread, so an answer that is
/// not the answer to this consent never reaches the token endpoint.
struct DriveRedirectDecision
{
    bool ok{false};
    QString code;
    QString refusal;
};

/// Parses one redirect the consent page returned to the app's custom scheme.
/// Accepts a code; refuses an `error` answer naming what Google said; refuses
/// a `state` that is not `expectedState`; refuses a redirect with no code at
/// all. Pure: a string in, a decision out, nothing stored.
DriveRedirectDecision driveParseRedirect(const QString &url,
                                         const QString &expectedState);

/// The form body the code exchange posts to Google's token endpoint:
/// grant_type=authorization_code, the client id, the redirect, the code, and
/// the code_verifier. No client secret exists and none is asked for.
QByteArray driveTokenRequestBody(const QString &code,
                                 const QString &codeVerifier,
                                 const QString &clientId,
                                 const QString &redirectUri);
