// The Drive consent seam. The Android client Kelby registered for
// com.kelbyvp.tripplanner is baked in as the default, the environment name
// TP_GOOGLE_DRIVE_CLIENT_ID still wins when it is set, and the consent URL
// carries the contract Google's installed-app flow needs - response_type=code,
// the drive.file scope and nothing wider, the custom-scheme redirect the
// manifest's intent-filter answers, and a PKCE S256 challenge over a verifier
// this build mints per consent. No client secret exists or is asked for. The
// redirect the consent page returns is parsed purely: a code is accepted, an
// error answer is refused, and a state that is not the one the consent URL
// carried is refused with it.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QRegularExpression>
#include <QUrl>
#include <QUrlQuery>

#include "DriveOAuth.h"
#include "DriveUploadTransport.h"

#include <kvp/auth/secretstore.h>

namespace {

const char kRegisteredClientId[] =
    "947896979289-nj6bifp5iv3lv3bobrpq5ikm535g8ma0.apps.googleusercontent.com";
const char kRegisteredRedirect[] =
    "com.googleusercontent.apps.947896979289-nj6bifp5iv3lv3bobrpq5ikm535g8ma0:/oauth2redirect";

// RFC 7636, appendix B. The one vector every S256 implementation answers.
const char kRfc7636Verifier[] = "dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk";
const char kRfc7636Challenge[] = "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM";

} // namespace

class TstDriveTransport : public QObject
{
    Q_OBJECT

private slots:
    void unsetEnvironmentConsentsAsTheRegisteredClient();
    void theEnvironmentStillWins();
    void consentUrlCarriesTheRegisteredContract();
    void consentUrlFollowsTheEnvironmentClient();
    void pkceChallengeAnswersTheRfcVector();
    void consentUrlCarriesThePkceChallengeOfTheMintedVerifier();
    void consentUrlAsksForNoClientSecret();
    void aFreshConsentMintsANewVerifierAndState();
    void theMintedVerifierIsOneGoogleAccepts();
    void redirectParseAcceptsTheCode();
    void redirectParseRejectsTheConsentError();
    void redirectParseRejectsAStateMismatch();
    void redirectParseRefusesARedirectWithNoCode();
    void tokenRequestBodyCarriesThePkceExchange();
};

void TstDriveTransport::unsetEnvironmentConsentsAsTheRegisteredClient()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");

    // Unset no longer means absent: the build consents as the registered
    // Android client baked into it.
    QCOMPARE(DriveUploadTransport::oauthClientId(),
             QLatin1String(kRegisteredClientId));
}

void TstDriveTransport::theEnvironmentStillWins()
{
    QVERIFY(qputenv("TP_GOOGLE_DRIVE_CLIENT_ID",
                    "env-client-id.apps.example.test"));

    QCOMPARE(DriveUploadTransport::oauthClientId(),
             QStringLiteral("env-client-id.apps.example.test"));

    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
}

void TstDriveTransport::consentUrlCarriesTheRegisteredContract()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);

    const QUrl url(transport.consentUrl());
    QCOMPARE(url.host(), QStringLiteral("accounts.google.com"));
    const QUrlQuery query(url);
    QCOMPARE(query.queryItemValue(QStringLiteral("client_id")),
             QLatin1String(kRegisteredClientId));
    QCOMPARE(query.queryItemValue(QStringLiteral("response_type")),
             QStringLiteral("code"));
    QCOMPARE(query.queryItemValue(QStringLiteral("scope")),
             QStringLiteral("drive.file"));
    QCOMPARE(query.queryItemValue(QStringLiteral("redirect_uri")),
             QLatin1String(kRegisteredRedirect));
    // PKCE rides the same URL: the S256 challenge over the verifier this
    // consent minted, named as S256 so Google never falls back to plain.
    QCOMPARE(query.queryItemValue(QStringLiteral("code_challenge")),
             drivePkceChallenge(transport.codeVerifier()));
    QCOMPARE(query.queryItemValue(QStringLiteral("code_challenge_method")),
             QStringLiteral("S256"));
    // The state the consent page must echo back, so the redirect parse can
    // refuse an answer that is not the answer to this consent.
    const QString state = query.queryItemValue(QStringLiteral("state"));
    QVERIFY(!state.isEmpty());
    QCOMPARE(state, transport.pendingState());
}

void TstDriveTransport::consentUrlFollowsTheEnvironmentClient()
{
    QVERIFY(qputenv("TP_GOOGLE_DRIVE_CLIENT_ID",
                    "env-client-id.apps.example.test"));
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);

    const QUrlQuery query(QUrl(transport.consentUrl()));
    QCOMPARE(query.queryItemValue(QStringLiteral("client_id")),
             QStringLiteral("env-client-id.apps.example.test"));
    // The redirect follows the effective client: its id reversed, the same
    // convention the baked-in contract uses.
    QCOMPARE(query.queryItemValue(QStringLiteral("redirect_uri")),
             QStringLiteral("test.example.apps.env-client-id:/oauth2redirect"));
    // The PKCE pair follows too: the challenge is always over the verifier
    // this consent minted, whichever client consented.
    QCOMPARE(query.queryItemValue(QStringLiteral("code_challenge")),
             drivePkceChallenge(transport.codeVerifier()));

    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
}

void TstDriveTransport::pkceChallengeAnswersTheRfcVector()
{
    QCOMPARE(drivePkceChallenge(QLatin1String(kRfc7636Verifier)),
             QLatin1String(kRfc7636Challenge));
}

void TstDriveTransport::consentUrlCarriesThePkceChallengeOfTheMintedVerifier()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);

    const QUrl first{transport.consentUrl()};
    const QUrlQuery firstQuery(first);
    QCOMPARE(firstQuery.queryItemValue(QStringLiteral("code_challenge")),
             drivePkceChallenge(transport.codeVerifier()));
}

void TstDriveTransport::aFreshConsentMintsANewVerifierAndState()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);

    const QString firstVerifier = transport.codeVerifier();
    const QString firstState = transport.pendingState();
    transport.consentUrl();

    // A second consent is a fresh decision: a new verifier and a new state,
    // and a challenge over the new verifier - never a replay of the last pair.
    QVERIFY(transport.codeVerifier() != firstVerifier);
    QVERIFY(transport.pendingState() != firstState);
    const QUrlQuery secondQuery{QUrl(transport.consentUrl())};
    QCOMPARE(secondQuery.queryItemValue(QStringLiteral("code_challenge")),
             drivePkceChallenge(transport.codeVerifier()));
    QCOMPARE(secondQuery.queryItemValue(QStringLiteral("state")),
             transport.pendingState());
}

void TstDriveTransport::consentUrlAsksForNoClientSecret()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);

    // An installed app holds no secret and asks for none: the whole exchange
    // stands on the PKCE pair and the redirect the manifest answers.
    const QUrlQuery query(QUrl(transport.consentUrl()));
    QVERIFY(query.queryItemValue(QStringLiteral("client_secret")).isEmpty());
}

void TstDriveTransport::theMintedVerifierIsOneGoogleAccepts()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    transport.consentUrl();

    // RFC 7636 4.1: 43 to 128 characters of the unreserved set, so the
    // exchange the challenge commits to is one Google will accept.
    const QString verifier = transport.codeVerifier();
    QVERIFY(verifier.size() >= 43 && verifier.size() <= 128);
    QVERIFY(QRegularExpression(QStringLiteral("^[A-Za-z0-9._~\-]+$"))
                .match(verifier)
                .hasMatch());
}

void TstDriveTransport::redirectParseAcceptsTheCode()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    transport.consentUrl();

    const QString url = QLatin1String(kRegisteredRedirect)
        + QStringLiteral("?code=4%2F0AdQ_0987654321&scope=drive.file&state=")
        + transport.pendingState();

    const DriveRedirectDecision decision = driveParseRedirect(url, transport.pendingState());
    QVERIFY(decision.ok);
    QCOMPARE(decision.code, QStringLiteral("4/0AdQ_0987654321"));
    QVERIFY(decision.refusal.isEmpty());
}

void TstDriveTransport::redirectParseRejectsTheConsentError()
{
    const QString url = QLatin1String(kRegisteredRedirect)
        + QStringLiteral("?error=access_denied&state=consent-state");

    // The traveler said no at the consent page: no code, and the refusal
    // names what Google said.
    const DriveRedirectDecision decision =
        driveParseRedirect(url, QStringLiteral("consent-state"));
    QVERIFY(!decision.ok);
    QVERIFY(decision.code.isEmpty());
    QCOMPARE(decision.refusal, QStringLiteral("access_denied"));
}

void TstDriveTransport::redirectParseRejectsAStateMismatch()
{
    const QString url = QLatin1String(kRegisteredRedirect)
        + QStringLiteral("?code=4%2F0AdQ_0987654321&state=another-consents-state");

    // A state that is not the one this consent carried is refused with the
    // code still unread - a mismatched answer is no answer to store.
    const DriveRedirectDecision decision =
        driveParseRedirect(url, QStringLiteral("consent-state"));
    QVERIFY(!decision.ok);
    QVERIFY(decision.code.isEmpty());
    QVERIFY(!decision.refusal.isEmpty());
}

void TstDriveTransport::redirectParseRefusesARedirectWithNoCode()
{
    const QString url = QLatin1String(kRegisteredRedirect)
        + QStringLiteral("?scope=drive.file&state=consent-state");

    const DriveRedirectDecision decision =
        driveParseRedirect(url, QStringLiteral("consent-state"));
    QVERIFY(!decision.ok);
    QVERIFY(decision.code.isEmpty());
}

void TstDriveTransport::tokenRequestBodyCarriesThePkceExchange()
{
    // The code exchange is the form body Google's token endpoint documents:
    // the authorization code, the client, the redirect, and the verifier the
    // challenge on the consent URL was made from. No client secret.
    const QByteArray body = driveTokenRequestBody(
        QStringLiteral("4/0AdQ_0987654321"), QLatin1String(kRfc7636Verifier),
        QLatin1String(kRegisteredClientId), QLatin1String(kRegisteredRedirect));

    const QUrlQuery form(QUrl(QString::fromUtf8(
        "https://token.test/?" + body)));
    QCOMPARE(form.queryItemValue(QStringLiteral("grant_type")),
             QStringLiteral("authorization_code"));
    QCOMPARE(form.queryItemValue(QStringLiteral("client_id")),
             QLatin1String(kRegisteredClientId));
    QCOMPARE(form.queryItemValue(QStringLiteral("redirect_uri")),
             QLatin1String(kRegisteredRedirect));
    QCOMPARE(form.queryItemValue(QStringLiteral("code")),
             QStringLiteral("4/0AdQ_0987654321"));
    QCOMPARE(form.queryItemValue(QStringLiteral("code_verifier")),
             QLatin1String(kRfc7636Verifier));
    QVERIFY(form.queryItemValue(QStringLiteral("client_secret")).isEmpty());
}

QTEST_MAIN(TstDriveTransport)
#include "tst_drive_transport.moc"
