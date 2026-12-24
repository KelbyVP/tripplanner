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
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <QUrl>
#include <QUrlQuery>

#include <atomic>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "DriveConsentSignIn.h"
#include "DriveOAuth.h"
#include "DriveTokenVault.h"
#include "TokenProtection.h"
#include "DriveUploadTransport.h"
#include "capture/DriveTransport.h"
#include "store/FileKeyValueStore.h"

#include <kvp/auth/secretstore.h>

#include <QTemporaryDir>

namespace {

const char kRegisteredClientId[] =
    "947896979289-nj6bifp5iv3lv3bobrpq5ikm535g8ma0.apps.googleusercontent.com";
const char kRegisteredRedirect[] =
    "com.googleusercontent.apps.947896979289-nj6bifp5iv3lv3bobrpq5ikm535g8ma0:/oauth2redirect";

// RFC 7636, appendix B. The one vector every S256 implementation answers.
const char kRfc7636Verifier[] = "dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk";
const char kRfc7636Challenge[] = "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM";

/// Opens no page and asks Play Services for nothing. The test then feeds the
/// redirect itself, which is what armForTest used to do on the production type.
DriveConsentConfig scriptedConsent()
{
    DriveConsentConfig config;
    config.openPage = [](const QString &) { return true; };
    return config;
}

// A scripted local HTTP server so the async Drive flow can be proven without
// the real Google endpoints. Each "METHOD path" is answered from a table.
struct LocalHttpServer
{
    QTcpServer server;
    QHash<QString, QPair<int, QByteArray>> scripts;
    QByteArray lastBody;
    QString lastMethod;
    QString lastTarget;
    QList<QByteArray> bodies;
    QStringList targets;

    bool start()
    {
        QObject::connect(&server, &QTcpServer::newConnection, [this]() {
            QTcpSocket *sock = server.nextPendingConnection();
            QObject::connect(sock, &QTcpSocket::readyRead, [this, sock]() {
                // Buffer until the full request has arrived: for a POST the
                // body may trail the headers by a packet, and answering before
                // it is read makes QNetworkAccessManager fail the reply.
                sock->setProperty("tp_buf",
                                  sock->property("tp_buf").toByteArray() + sock->readAll());
                const QByteArray req = sock->property("tp_buf").toByteArray();
                const int headerEnd = req.indexOf("\r\n\r\n");
                if (headerEnd < 0)
                    return;
                const QByteArray head = req.left(headerEnd);
                int bodyLen = 0;
                const QList<QByteArray> lines = head.split('\n');
                for (const QByteArray &ln : lines) {
                    const QByteArray tr = ln.trimmed().toLower();
                    if (tr.startsWith("content-length:"))
                        bodyLen = tr.mid(15).trimmed().toInt();
                }
                if (bodyLen > 0 && req.size() < headerEnd + 4 + bodyLen)
                    return; // body not fully read yet
                lastBody = req.mid(headerEnd + 4, bodyLen);
                const int lineEnd = head.indexOf("\r\n");
                const QString line = QString::fromLatin1(head.left(lineEnd));
                const int space = line.indexOf(QLatin1Char(' '));
                const QString method = line.left(space);
                const int pathStart = space + 1;
                const int pathEnd = line.indexOf(QLatin1Char(' '), pathStart);
                lastMethod = method;
                lastTarget = line.mid(pathStart, pathEnd - pathStart);
                bodies.append(lastBody);
                targets.append(lastTarget);
                QString path = lastTarget;
                const int qMark = path.indexOf(QLatin1Char('?'));
                if (qMark >= 0)
                    path.truncate(qMark);
                const auto hit = scripts.value(method + QLatin1Char(' ') + path);
                const int status = hit.first ? hit.first : 404;
                const QByteArray body = hit.second;
                const QByteArray hdr = QByteArrayLiteral("HTTP/1.1 ")
                    + QByteArray::number(status) + QByteArrayLiteral(" OK\r\n")
                    + QByteArrayLiteral("Content-Type: application/json\r\n")
                    + QByteArrayLiteral("Content-Length: ") + QByteArray::number(body.size())
                    + QByteArrayLiteral("\r\nConnection: close\r\n\r\n");
                sock->write(hdr + body);
                sock->disconnectFromHost();
            });
            QObject::connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
        });
        return server.listen(QHostAddress::LocalHost, 0);
    }

    QUrl baseUrl() const
    {
        return QUrl(QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort()));
    }

    void script(const QString &method, const QString &path, int status, const QByteArray &body)
    {
        scripts.insert(method + QLatin1Char(' ') + path, qMakePair(status, body));
    }
};

struct HttpsHandlerGuard
{
    HttpsHandlerGuard(QObject *receiver, const char *method)
    {
        QDesktopServices::setUrlHandler(QStringLiteral("https"), receiver, method);
    }
    ~HttpsHandlerGuard()
    {
        QDesktopServices::unsetUrlHandler(QStringLiteral("https"));
    }
};

TokenCodec wrappingCodec(bool failProtect = false, bool failUnprotect = false)
{
    auto protect = [failProtect](const QString &plain, QString *out, QString *error) {
        if (failProtect) {
            if (error)
                *error = QStringLiteral("DPAPI protect failed");
            return false;
        }
        if (out)
            *out = QStringLiteral("wrap:")
                + QString::fromLatin1(plain.toUtf8().toBase64());
        return true;
    };
    auto unprotect = [failUnprotect](const QString &stored, QString *out, QString *error) {
        if (failUnprotect) {
            if (error)
                *error = QStringLiteral("DPAPI unprotect failed");
            return false;
        }
        const QString payload = stored.mid(5);
        const QByteArray raw = QByteArray::fromBase64(
            payload.toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
        if (raw.isEmpty() && !payload.isEmpty()) {
            if (error)
                *error = QStringLiteral("DPAPI unprotect failed");
            return false;
        }
        if (out)
            *out = QString::fromUtf8(raw);
        return true;
    };
    return TokenCodec(QStringLiteral("wrap:"), protect, unprotect);
}

QString writeBytes(const QString &dir, const QString &name, const QByteArray &bytes)
{
    const QString path = QDir(dir).filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return {};
    file.write(bytes);
    file.close();
    return path;
}

} // namespace

// Catches the consent page so startSignIn never asks the desktop to open it.
class HttpsCatcher : public QObject
{
    Q_OBJECT
public:
    int calls = 0;
public slots:
    void take(const QUrl &) { ++calls; }
};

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
    void parseSuccessBodyCarriesTheToken();
    void refreshBodyCarriesNoClientSecret();
    void missingRefreshTokenIsKeptAbsent();
    void missingOrNonPositiveExpiresInIsRefused();
    void nonBearerIsRefused();
    void driveFileAndTheFullUrlAreAccepted();
    void aWiderScopeIsRefused();
    void missingScopeIsRefusedUnlessRefreshing();
    void acceptLaunchUrlIsCallableWithAString();
    void acceptRedirectReturnsBeforeTheQueuedFinished();
    void secondDeliveryIsIgnoredWhileExchanging();
    void anExchangeAnswerMissingOrWiderScopeIsRefusedByTheWire();
    void theExchangeStoresTheRecordTheWireMinted();
    void consentUrlPersistsThePendingConsent();
    void playServicesGrantIsStoredWithoutARefreshToken();
    void authRequestCodeFitsInSixteenBits();
    void grantPollKeepsAskingAfterTheSheetCloses();
    void folderCreatePostsToTheFilesCollection();
    void accessRefresherRefusesAnEmptyToken();
    void putFileLaterReturnsBeforeTheFileIsRead();
    void putLaterRefusesEmptyFolderWithoutHttp();
    void putManifestLaterUploadsIndexJsonWithParents();
    void theSyncStubsRefuseWithoutASocket();
    void aGrantWithoutATokenOrAScopeIsNotStored();
    void accountLabelFallsBackToTheEmail();
    void uploadsWithoutAUsableTokenAreRefused();
    void aRefusedRefreshNamesItself();
    void aRefreshUploadsWithTheMintedAccessToken();
    void anAccessRefresherUploadsOrKeepsTheHttpError();
    void anInvalidGrantTellsTheListener();
    void anUnreadableFileNamesOpenFailed();
    void aSecondUploadWaitsForTheReader();
    void theNextUploadJoinsTheFinishedReader();
    void destroyingTheTransportDropsTheQueuedRead();
    void aDyingEngineDropsTheReply();
    void aConsentPageThatDoesNotOpenCompletesAsNoConsent();
    void aConsentThatOpenedIsClearedWhenTheSignInDies();
    void aRedirectWithNoConsentIsNotConsumed();
    void aRedirectOnAnotherSchemeDoesNotCancelTheConsent();
    void aRefusedExchangeCompletesTheRedirectWithNoConsent();
    void aScriptedOpenerThatRefusesCompletesAsNoConsent();
    void anOpenedConsentIsThePendingOneUntilItIsClearedOrReplaced();
    void uploadEndpointAndEmptyFolderParentContract();
    void expiredToken401RetryRefreshInvalidGrantAndAsyncQuota();
    void desktopClientIdSecretAndLoopbackRedirectUriContract();
    void windowsLoopbackServerCompletesConsentAndServesClosingHtml();
    void driveRefreshTokenIsWrappedAndRoundTrips();
    void legacyUnwrappedDriveRefreshTokenMigratesToWrappedOnce();
    void failedDriveSealRefusesToStorePlaintext();
    void corruptWrappedDriveRefreshTokenFailsClosed();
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

    const QUrl url(transport.consentUrl(QStringLiteral("scope_d")));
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

    const QUrlQuery query(QUrl(transport.consentUrl(QStringLiteral("scope_d"))));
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

    const QUrl first{transport.consentUrl(QStringLiteral("scope_d"))};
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
    transport.consentUrl(QStringLiteral("scope_d"));

    // A second consent is a fresh decision: a new verifier and a new state,
    // and a challenge over the new verifier - never a replay of the last pair.
    QVERIFY(transport.codeVerifier() != firstVerifier);
    QVERIFY(transport.pendingState() != firstState);
    const QUrlQuery secondQuery{QUrl(transport.consentUrl(QStringLiteral("scope_d")))};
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
    const QUrlQuery query(QUrl(transport.consentUrl(QStringLiteral("scope_d"))));
    QVERIFY(query.queryItemValue(QStringLiteral("client_secret")).isEmpty());
}

void TstDriveTransport::theMintedVerifierIsOneGoogleAccepts()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    transport.consentUrl(QStringLiteral("scope_d"));

    // RFC 7636 4.1: 43 to 128 characters of the unreserved set, so the
    // exchange the challenge commits to is one Google will accept.
    const QString verifier = transport.codeVerifier();
    QVERIFY(verifier.size() >= 43 && verifier.size() <= 128);
    QVERIFY(QRegularExpression(QStringLiteral("^[A-Za-z0-9._~-]+$"))
                .match(verifier)
                .hasMatch());
}

void TstDriveTransport::redirectParseAcceptsTheCode()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    transport.consentUrl(QStringLiteral("scope_d"));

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

void TstDriveTransport::parseSuccessBodyCarriesTheToken()
{
    // The full token answer Google's token endpoint returns: a short-lived
    // access token, its drive.file scope, Bearer token_type, and the expiry.
    // A refresh flag is part of the signature, but the token itself never
    // tells whether it was minted by an exchange or a refresh - the refusal
    // below is the whole behavior the flag changes.
    const QJsonObject body{
        {QStringLiteral("access_token"), QStringLiteral("ya.AAAA")},
        {QStringLiteral("expires_in"), 3599},
        {QStringLiteral("scope"), QStringLiteral("drive.file")},
        {QStringLiteral("token_type"), QStringLiteral("Bearer")},
    };
    const DriveParsedToken parsed =
        driveParseTokenResponse(QJsonDocument(body).toJson(QJsonDocument::Compact),
                                /*refresh=*/false);
    QVERIFY(parsed.ok);
    QVERIFY(parsed.refusal.isEmpty());
    QCOMPARE(parsed.accessToken, QStringLiteral("ya.AAAA"));
    QCOMPARE(parsed.expiresIn, 3599);
    QVERIFY(parsed.refreshToken.isEmpty());
}

void TstDriveTransport::refreshBodyCarriesNoClientSecret()
{
    // The refresh grant is a form body Google's token endpoint documents: the
    // grant type, the client, and the refresh token. An installed app has no
    // secret, so none is asked for - the refresh rides the client id alone.
    const QByteArray body = driveRefreshRequestBody(
        QStringLiteral("1//refresh"), QLatin1String(kRegisteredClientId));

    const QUrlQuery form(QUrl(QString::fromUtf8(
        "https://token.test/?" + body)));
    QCOMPARE(form.queryItemValue(QStringLiteral("grant_type")),
             QStringLiteral("refresh_token"));
    QCOMPARE(form.queryItemValue(QStringLiteral("client_id")),
             QLatin1String(kRegisteredClientId));
    QCOMPARE(form.queryItemValue(QStringLiteral("refresh_token")),
             QStringLiteral("1//refresh"));
    QVERIFY(form.queryItemValue(QStringLiteral("client_secret")).isEmpty());
}

void TstDriveTransport::missingRefreshTokenIsKeptAbsent()
{
    // An exchange answer carries no refresh_token: Google issues the refresh
    // token once, on the consent. Absence is preserved as absence - the parsed
    // token never invents an empty string that read as present.
    const QJsonObject body{
        {QStringLiteral("access_token"), QStringLiteral("ya.AAAA")},
        {QStringLiteral("expires_in"), 3599},
        {QStringLiteral("scope"), QStringLiteral("drive.file")},
        {QStringLiteral("token_type"), QStringLiteral("Bearer")},
    };
    const DriveParsedToken parsed =
        driveParseTokenResponse(QJsonDocument(body).toJson(QJsonDocument::Compact),
                                /*refresh=*/false);
    QVERIFY(parsed.ok);
    QVERIFY(parsed.refreshToken.isEmpty());
    // And with a refresh_token present it is carried.
    QJsonObject withRefresh = body;
    withRefresh.insert(QStringLiteral("refresh_token"),
                       QStringLiteral("1//abc"));
    const DriveParsedToken carried =
        driveParseTokenResponse(QJsonDocument(withRefresh).toJson(QJsonDocument::Compact),
                                /*refresh=*/false);
    QVERIFY(carried.ok);
    QCOMPARE(carried.refreshToken, QStringLiteral("1//abc"));
}

void TstDriveTransport::missingOrNonPositiveExpiresInIsRefused()
{
    // expires_in is the token's lifetime. Missing or non-positive means the
    // answer cannot be trusted to expire; it is refused, whichever flag.
    QJsonObject missing = {
        {QStringLiteral("access_token"), QStringLiteral("ya.AAAA")},
        {QStringLiteral("scope"), QStringLiteral("drive.file")},
        {QStringLiteral("token_type"), QStringLiteral("Bearer")},
    };
    DriveParsedToken parsed = driveParseTokenResponse(
        QJsonDocument(missing).toJson(QJsonDocument::Compact), false);
    QVERIFY(!parsed.ok);

    QJsonObject zero = missing;
    zero.insert(QStringLiteral("expires_in"), 0);
    parsed = driveParseTokenResponse(
        QJsonDocument(zero).toJson(QJsonDocument::Compact), false);
    QVERIFY(!parsed.ok);

    QJsonObject negative = missing;
    negative.insert(QStringLiteral("expires_in"), -1);
    parsed = driveParseTokenResponse(
        QJsonDocument(negative).toJson(QJsonDocument::Compact), false);
    QVERIFY(!parsed.ok);

    // The flag does not relax the lifetime: refresh=true is refused too.
    parsed = driveParseTokenResponse(
        QJsonDocument(zero).toJson(QJsonDocument::Compact), true);
    QVERIFY(!parsed.ok);
}

void TstDriveTransport::nonBearerIsRefused()
{
    // Google's token endpoint always says Bearer. A token_type that is not
    // exactly Bearer is refused - this half reads what it answers, it does
    // not guess at a bearer it was never shown.
    const QJsonObject body{
        {QStringLiteral("access_token"), QStringLiteral("ya.AAAA")},
        {QStringLiteral("expires_in"), 3599},
        {QStringLiteral("scope"), QStringLiteral("drive.file")},
        {QStringLiteral("token_type"), QStringLiteral("mac")},
    };
    const DriveParsedToken parsed =
        driveParseTokenResponse(QJsonDocument(body).toJson(QJsonDocument::Compact),
                                /*refresh=*/false);
    QVERIFY(!parsed.ok);
    QVERIFY(!parsed.refusal.isEmpty());
}

void TstDriveTransport::driveFileAndTheFullUrlAreAccepted()
{
    // Google names the scope two ways - the short drive.file and the full
    // https://www.googleapis.com/auth/drive.file URL. Both mean the same
    // drive.file contract, so both are accepted and neither is wider.
    for (const QString &scope : {
             QStringLiteral("drive.file"),
             QStringLiteral("https://www.googleapis.com/auth/drive.file"),
         }) {
        const QJsonObject body{
            {QStringLiteral("access_token"), QStringLiteral("ya.AAAA")},
            {QStringLiteral("expires_in"), 3599},
            {QStringLiteral("scope"), scope},
            {QStringLiteral("token_type"), QStringLiteral("Bearer")},
        };
        const DriveParsedToken parsed = driveParseTokenResponse(
            QJsonDocument(body).toJson(QJsonDocument::Compact), false);
        QVERIFY2(parsed.ok, qPrintable(scope));
        QVERIFY(parsed.refusal.isEmpty());
    }
}

void TstDriveTransport::aWiderScopeIsRefused()
{
    // The token must be drive.file and nothing wider. A scope that names more
    // than the backup needs - here drive.appfolder or the drive.file URL plus
    // drive - is refused, so a refresh can never escalate past the consent.
    for (const QString &scope : {
             QStringLiteral("drive.file https://www.googleapis.com/auth/drive.appfolder"),
             QStringLiteral("https://www.googleapis.com/auth/drive.file "
                            "https://www.googleapis.com/auth/drive"),
             QStringLiteral("https://www.googleapis.com/auth/drive.appfolder"),
         }) {
        const QJsonObject body{
            {QStringLiteral("access_token"), QStringLiteral("ya.AAAA")},
            {QStringLiteral("expires_in"), 3599},
            {QStringLiteral("scope"), scope},
            {QStringLiteral("token_type"), QStringLiteral("Bearer")},
        };
        const DriveParsedToken parsed = driveParseTokenResponse(
            QJsonDocument(body).toJson(QJsonDocument::Compact), false);
        QVERIFY2(!parsed.ok, qPrintable(scope));
        QVERIFY(!parsed.refusal.isEmpty());
    }
}

void TstDriveTransport::missingScopeIsRefusedUnlessRefreshing()
{
    // Missing scope is the one thing the flag changes: a code exchange answer
    // without scope is refused - this half will not infer the scope a refresh
    // would widen. But a refresh answer without scope is accepted, because
    // the refresh kept the consent's drive.file scope and Google only reports
    // it back.
    const QJsonObject body{
        {QStringLiteral("access_token"), QStringLiteral("ya.AAAA")},
        {QStringLiteral("expires_in"), 3599},
        {QStringLiteral("token_type"), QStringLiteral("Bearer")},
    };
    const QByteArray json = QJsonDocument(body).toJson(QJsonDocument::Compact);
    QVERIFY(!driveParseTokenResponse(json, /*refresh=*/false).ok);
    const DriveParsedToken refreshed =
        driveParseTokenResponse(json, /*refresh=*/true);
    QVERIFY(refreshed.ok);
    QVERIFY(refreshed.refusal.isEmpty());
}

void TstDriveTransport::acceptLaunchUrlIsCallableWithAString()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    DriveConsentSignIn signIn(&transport, scriptedConsent());
    signIn.startSignIn(QStringLiteral("scope_d"),
                       [](const QString &, const QString &, bool) {});

    // A scripted call with a plain string: consumed, no crash. The URL is an
    // answer on the app's own scheme to a consent that is on the table.
    QVERIFY(signIn.acceptLaunchUrl(QLatin1String(kRegisteredRedirect)
            + QStringLiteral("?error=access_denied&state=consent-state")));
}

void TstDriveTransport::acceptRedirectReturnsBeforeTheQueuedFinished()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    LocalHttpServer http;
    QVERIFY(http.start());

    QJsonObject tokenBody;
    tokenBody.insert(QStringLiteral("access_token"), QStringLiteral("scripted-token"));
    tokenBody.insert(QStringLiteral("refresh_token"), QStringLiteral("1//scripted-refresh"));
    tokenBody.insert(QStringLiteral("expires_in"), 3599);
    tokenBody.insert(QStringLiteral("scope"), QStringLiteral("drive.file"));
    tokenBody.insert(QStringLiteral("token_type"), QStringLiteral("Bearer"));
    http.script(QStringLiteral("POST"), QStringLiteral("/token"), 200,
                QJsonDocument(tokenBody).toJson(QJsonDocument::Compact));
    QJsonObject folderBody;
    folderBody.insert(QStringLiteral("files"),
                      QJsonArray{QJsonObject{{QStringLiteral("id"), QStringLiteral("folder-1")}}});
    http.script(QStringLiteral("GET"), QStringLiteral("/files"), 200,
                QJsonDocument(folderBody).toJson(QJsonDocument::Compact));
    QJsonObject aboutBody;
    aboutBody.insert(QStringLiteral("user"),
                     QJsonObject{{QStringLiteral("displayName"), QStringLiteral("Kelby")}});
    http.script(QStringLiteral("GET"), QStringLiteral("/about"), 200,
                QJsonDocument(aboutBody).toJson(QJsonDocument::Compact));

    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));

    // startSignIn mints the verifier and the state this sign-in must echo back.
    // The injected opener reports the page open and does not launch one.
    QString gotAccount;
    QString gotFolder;
    bool gotOk = false;
    bool got = false;
    DriveConsentSignIn signIn(&transport, scriptedConsent());
    signIn.startSignIn(QStringLiteral("scope_d"),
                       [&](const QString &accountId, const QString &folderId,
                           bool ok) {
        gotAccount = accountId;
        gotFolder = folderId;
        gotOk = ok;
        got = true;
    });

    // The consent answered with a code on the app's custom scheme. A state
    // mismatch would be refused; ours matches.
    const QString redirect = QLatin1String(kRegisteredRedirect)
        + QStringLiteral("?code=4%2F0AdQ_scripted&scope=drive.file&state=")
        + transport.pendingState();

    const bool consumed = signIn.acceptLaunchUrl(redirect);
    QVERIFY(consumed);

    // acceptRedirect has already returned, so the exchange and the folder and
    // the account are all still queued - the completion has NOT run yet.
    QVERIFY(!got);

    // Let the event loop deliver the queued finished signals.
    QTRY_VERIFY_WITH_TIMEOUT(got, 5000);
    QCOMPARE(gotAccount, QStringLiteral("Kelby"));
    QCOMPARE(gotFolder, QStringLiteral("folder-1"));
    QVERIFY(gotOk);
}

void TstDriveTransport::secondDeliveryIsIgnoredWhileExchanging()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    LocalHttpServer http;
    QVERIFY(http.start());

    QJsonObject tokenBody;
    tokenBody.insert(QStringLiteral("access_token"), QStringLiteral("scripted-token"));
    tokenBody.insert(QStringLiteral("refresh_token"), QStringLiteral("1//scripted-refresh"));
    tokenBody.insert(QStringLiteral("expires_in"), 3599);
    tokenBody.insert(QStringLiteral("scope"), QStringLiteral("drive.file"));
    tokenBody.insert(QStringLiteral("token_type"), QStringLiteral("Bearer"));
    http.script(QStringLiteral("POST"), QStringLiteral("/token"), 200,
                QJsonDocument(tokenBody).toJson(QJsonDocument::Compact));
    QJsonObject folderBody;
    folderBody.insert(QStringLiteral("files"),
                      QJsonArray{QJsonObject{{QStringLiteral("id"), QStringLiteral("folder-1")}}});
    http.script(QStringLiteral("GET"), QStringLiteral("/files"), 200,
                QJsonDocument(folderBody).toJson(QJsonDocument::Compact));
    QJsonObject aboutBody;
    aboutBody.insert(QStringLiteral("user"),
                     QJsonObject{{QStringLiteral("displayName"), QStringLiteral("Kelby")}});
    http.script(QStringLiteral("GET"), QStringLiteral("/about"), 200,
                QJsonDocument(aboutBody).toJson(QJsonDocument::Compact));

    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));
    int completions = 0;
    DriveConsentSignIn signIn(&transport, scriptedConsent());
    signIn.startSignIn(QStringLiteral("scope_d"),
                       [&](const QString &, const QString &, bool) { ++completions; });

    const QString redirect = QLatin1String(kRegisteredRedirect)
        + QStringLiteral("?code=4%2F0AdQ_scripted&scope=drive.file&state=")
        + transport.pendingState();
    QVERIFY(signIn.acceptLaunchUrl(redirect));
    // The same consent arriving twice while the exchange is in flight is a
    // duplicate delivery: it is consumed but never completes twice.
    QVERIFY(signIn.acceptLaunchUrl(redirect));
    QTRY_VERIFY_WITH_TIMEOUT(completions == 1, 5000);
    QCOMPARE(completions, 1);
}

void TstDriveTransport::anExchangeAnswerMissingOrWiderScopeIsRefusedByTheWire()
{
    // The production code exchange must refuse the answer the pure parser
    // refuses: driveParseTokenResponse(body, refresh=false) runs on the 200
    // body inside DriveHttp::exchangeCode, so a missing scope - or one wider
    // than the consent asked - completes with no token, names itself in
    // lastState, and stores nothing. The refusal cannot live only in the
    // parser's own tests.
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    LocalHttpServer http;
    QVERIFY(http.start());

    // Missing scope: an exchange answer must say what it earned.
    QJsonObject noScope{
        {QStringLiteral("access_token"), QStringLiteral("scripted-token")},
        {QStringLiteral("expires_in"), 3599},
        {QStringLiteral("token_type"), QStringLiteral("Bearer")},
    };
    http.script(QStringLiteral("POST"), QStringLiteral("/token-no-scope"), 200,
                QJsonDocument(noScope).toJson(QJsonDocument::Compact));
    // Wider than the consent: drive.file plus drive is more than the backup
    // needs, and the exchange may not widen past the consent.
    QJsonObject wider{
        {QStringLiteral("access_token"), QStringLiteral("scripted-token")},
        {QStringLiteral("expires_in"), 3599},
        {QStringLiteral("scope"),
         QStringLiteral("drive.file https://www.googleapis.com/auth/drive")},
        {QStringLiteral("token_type"), QStringLiteral("Bearer")},
    };
    http.script(QStringLiteral("POST"), QStringLiteral("/token-wider"), 200,
                QJsonDocument(wider).toJson(QJsonDocument::Compact));

    QTemporaryDir tmp;
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);

    DriveUploadTransport noScopeTransport(secrets);
    noScopeTransport.setScriptEndpoints(
        http.baseUrl().toString() + QStringLiteral("/token-no-scope"),
        http.baseUrl().toString() + QStringLiteral("/files"),
        http.baseUrl().toString() + QStringLiteral("/about"));
    noScopeTransport.consentUrl(QStringLiteral("scope_nos"));
    DriveUploadTransport widerTransport(secrets);
    widerTransport.setScriptEndpoints(
        http.baseUrl().toString() + QStringLiteral("/token-wider"),
        http.baseUrl().toString() + QStringLiteral("/files"),
        http.baseUrl().toString() + QStringLiteral("/about"));
    widerTransport.consentUrl(QStringLiteral("scope_wide"));

    QString noScopeToken = QStringLiteral("unset");
    QString widerToken = QStringLiteral("unset");
    noScopeTransport.exchangeCode(QStringLiteral("4/0AdQ_scripted"),
        [&](const QString &token) { noScopeToken = token; });
    widerTransport.exchangeCode(QStringLiteral("4/0AdQ_scripted"),
        [&](const QString &token) { widerToken = token; });
    QTRY_VERIFY_WITH_TIMEOUT(noScopeToken.isEmpty() && widerToken.isEmpty(), 5000);
    QCOMPARE(noScopeTransport.lastState(), QStringLiteral("token_refused"));
    QCOMPARE(widerTransport.lastState(), QStringLiteral("token_refused"));
    // A refused exchange stores nothing under either scope's token ref.
    QVERIFY(!secrets.secret(QStringLiteral("tripplanner.drive.token.scope_nos")).ok());
    QVERIFY(!secrets.secret(QStringLiteral("tripplanner.drive.token.scope_wide")).ok());
}

void TstDriveTransport::theExchangeStoresTheRecordTheWireMinted()
{
    // The exchange completion stores the token record - access, refresh,
    // expiry, scope - under the consented scope's token_ref, the record
    // resolveToken and refreshTokenFor read back. Storing the bare
    // access-token string left nothing a putFileLater could resolve and
    // nothing a refresh could refresh, so every upload died done(false) and
    // the backup died with the access token's expiry.
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    LocalHttpServer http;
    QVERIFY(http.start());

    QJsonObject tokenBody{
        {QStringLiteral("access_token"), QStringLiteral("scripted-token")},
        {QStringLiteral("refresh_token"), QStringLiteral("1//scripted-refresh")},
        {QStringLiteral("expires_in"), 3599},
        {QStringLiteral("scope"), QStringLiteral("drive.file")},
        {QStringLiteral("token_type"), QStringLiteral("Bearer")},
    };
    http.script(QStringLiteral("POST"), QStringLiteral("/token"), 200,
                QJsonDocument(tokenBody).toJson(QJsonDocument::Compact));

    QTemporaryDir tmp;
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    DriveUploadTransport transport(secrets);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));
    transport.consentUrl(QStringLiteral("scope_d"));

    QString gotToken;
    transport.exchangeCode(QStringLiteral("4/0AdQ_scripted"),
        [&](const QString &token) { gotToken = token; });
    QTRY_VERIFY_WITH_TIMEOUT(!gotToken.isEmpty(), 5000);
    QCOMPARE(gotToken, QStringLiteral("scripted-token"));

    // What consent wrote is a record, not a bare string.
    const auto stored =
        secrets.secret(QStringLiteral("tripplanner.drive.token.scope_d"));
    QVERIFY(stored.ok());
    const QJsonObject record =
        QJsonDocument::fromJson(stored.value().toUtf8()).object();
    QCOMPARE(record.value(QStringLiteral("access_token")).toString(),
             QStringLiteral("scripted-token"));
    const QString rawRefresh = record.value(QStringLiteral("refresh_token")).toString();
    QString plainRefresh;
    QVERIFY(TokenCodec::platform().open(rawRefresh, &plainRefresh));
    QCOMPARE(plainRefresh, QStringLiteral("1//scripted-refresh"));
#ifdef Q_OS_WIN
    QVERIFY(rawRefresh.startsWith(QStringLiteral("dpapi:")));
#endif
    QCOMPARE(record.value(QStringLiteral("expires_in")).toInt(), 3599);
    QCOMPARE(record.value(QStringLiteral("scope")).toString(),
             QStringLiteral("drive.file"));
    // refreshTokenFor reads back what consent wrote, so the token survives
    // its access expiry.
    QCOMPARE(transport.refreshTokenFor(QStringLiteral("scope_d")),
             QStringLiteral("1//scripted-refresh"));
}

void TstDriveTransport::consentUrlPersistsThePendingConsent()
{
    // NullSecretStore rejects every write, so it cannot prove the pending
    // persisted. Use a real key/value backing the way the plan's tests do:
    // consentUrl writes the pending scope and verifier before the URL returns.
    QTemporaryDir tmp;
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    DriveUploadTransport transport(secrets);
    transport.consentUrl(QStringLiteral("scope_x"));

    QCOMPARE(transport.pendingScopeId(), QStringLiteral("scope_x"));
    QVERIFY(!transport.codeVerifier().isEmpty());
    const auto scope = secrets.secret(QStringLiteral("tripplanner.drive.pending"));
    QVERIFY(scope.ok());
    QCOMPARE(scope.value(), QStringLiteral("scope_x"));
    const auto verifier = secrets.secret(QStringLiteral("tripplanner.drive.pending.verifier"));
    QVERIFY(verifier.ok());
    QCOMPARE(verifier.value(), transport.codeVerifier());
}

void TstDriveTransport::playServicesGrantIsStoredWithoutARefreshToken()
{
    QTemporaryDir tmp;
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    DriveUploadTransport transport(secrets);
    transport.consentUrl(QStringLiteral("scope_d"));

    transport.storeGrantedAccess(QStringLiteral("ya29.granted"), 3600);

    const auto stored = secrets.secret(QStringLiteral("tripplanner.drive.token.scope_d"));
    QVERIFY(stored.ok());
    const QJsonObject record = QJsonDocument::fromJson(stored.value().toUtf8()).object();
    QCOMPARE(record.value(QStringLiteral("access_token")).toString(),
             QStringLiteral("ya29.granted"));
    QCOMPARE(record.value(QStringLiteral("scope")).toString(),
             QStringLiteral("drive.file"));
    QVERIFY(record.value(QStringLiteral("refresh_token")).toString().isEmpty());
    QVERIFY(transport.refreshTokenFor(QStringLiteral("scope_d")).isEmpty());
}

void TstDriveTransport::authRequestCodeFitsInSixteenBits()
{
    const int code = driveAuthRequestCode();
    QVERIFY(code > 0);
    QCOMPARE(code & ~0xFFFF, 0);
    QVERIFY(driveAuthRequestMatches(code));
    QVERIFY(driveAuthRequestMatches(code & 0xFFFF));
    QVERIFY(!driveAuthRequestMatches(code + 1));
    // The code that shipped in 0.6.32. Android handed back the low 16 bits
    // and the receiver dropped the grant.
    QVERIFY(!driveAuthRequestMatches(0x445256));
    QVERIFY(driveAuthRequestMatches(0x5256) == (code == 0x5256));
}

void TstDriveTransport::grantPollKeepsAskingAfterTheSheetCloses()
{
    QCOMPARE(driveGrantPollDelayMs(0), 0);
    QCOMPARE(driveGrantPollDelayMs(1), 400);
    QCOMPARE(driveGrantPollDelayMs(2), 1000);
    QCOMPARE(driveGrantPollDelayMs(3), 2000);
    QCOMPARE(driveGrantPollDelayMs(4), 4000);
    QCOMPARE(driveGrantPollDelayMs(5), 8000);
    QVERIFY(driveGrantPollDelayMs(1) > driveGrantPollDelayMs(0));
    QVERIFY(driveGrantPollDelayMs(5) > driveGrantPollDelayMs(1));
    QCOMPARE(driveGrantPollDelayMs(6), -1);
    QCOMPARE(driveGrantPollDelayMs(-1), -1);

    QFile java(QStringLiteral(TP_REPO_ROOT)
               + QStringLiteral("/app/android/src/com/kelbyvp/tripplanner/DriveConsentActivity.java"));
    QVERIFY2(java.open(QIODevice::ReadOnly),
             "the consent sheet must return to our activity");
    const QByteArray activity = java.readAll();
    QVERIFY(activity.contains("onActivityResult"));
    QVERIFY(activity.contains("deliverResult"));

    QFile manifest(QStringLiteral(TP_REPO_ROOT)
                   + QStringLiteral("/app/android/AndroidManifest.xml"));
    QVERIFY(manifest.open(QIODevice::ReadOnly));
    QVERIFY(manifest.readAll().contains("DriveConsentActivity"));
}

void TstDriveTransport::folderCreatePostsToTheFilesCollection()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"), QStringLiteral("/files"), 200,
                QByteArrayLiteral("{\"files\":[]}"));
    http.script(QStringLiteral("POST"), QStringLiteral("/files"), 201,
                QByteArrayLiteral("{\"id\":\"made-1\"}"));

    QTemporaryDir tmp;
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    DriveUploadTransport transport(secrets);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));

    QString folderId;
    bool got = false;
    transport.ensureOwnFolder(QStringLiteral("ya29.granted"),
                              [&](const QString &id) {
                                  folderId = id;
                                  got = true;
                              });
    QTRY_VERIFY_WITH_TIMEOUT(got, 5000);
    QCOMPARE(folderId, QStringLiteral("made-1"));
    QCOMPARE(http.lastMethod, QStringLiteral("POST"));
    QCOMPARE(http.lastTarget, QStringLiteral("/files"));
}

void TstDriveTransport::accessRefresherRefusesAnEmptyToken()
{
    QTemporaryDir tmp;
    const QString path = QDir(tmp.path()).filePath(QStringLiteral("shot.jpg"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("jpeg");
    file.close();

    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    DriveUploadTransport transport(secrets);
    transport.setAccessRefresher([](const std::function<void(const QString &)> &done) {
        done(QString());
    });

    DriveBackupTarget target;
    target.scopeId = QStringLiteral("scope_d");
    target.folderId = QStringLiteral("folder-1");
    CaptureRecord row;
    row.mime = QStringLiteral("image/jpeg");
    bool finished = false;
    bool uploaded = true;
    transport.putFileLater(target, row, path, [&](bool ok) {
        uploaded = ok;
        finished = true;
    });
    QTRY_VERIFY_WITH_TIMEOUT(finished, 3000);
    QVERIFY(!uploaded);
    QCOMPARE(transport.lastState(), QStringLiteral("no_token"));
}

void TstDriveTransport::putFileLaterReturnsBeforeTheFileIsRead()
{
#ifndef Q_OS_WIN
    QSKIP("The slow-read proof uses a Windows named pipe.");
#else
    // The writer holds the bytes for 800 ms after the reader connects. A
    // caller-thread readAll cannot return until that hold ends. The worker
    // contract queues the read and returns while the hold is still in force.
    const QString path =
        QStringLiteral("\\\\.\\pipe\\tp-drive-slow-%1").arg(GetCurrentProcessId());
    const QByteArray payload("SLOWJPEG");
    std::atomic<bool> pipeReady{false};
    std::atomic<int> writerError{0};
    QThread *holder = QThread::create([path, payload, &pipeReady, &writerError]() {
        const std::wstring wide = path.toStdWString();
        HANDLE pipe = CreateNamedPipeW(
            wide.c_str(), PIPE_ACCESS_OUTBOUND,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            1, 65536, 65536, 0, nullptr);
        if (pipe == INVALID_HANDLE_VALUE) {
            writerError = static_cast<int>(GetLastError());
            pipeReady = true;
            return;
        }
        pipeReady = true;
        const BOOL connected = ConnectNamedPipe(pipe, nullptr)
            || GetLastError() == ERROR_PIPE_CONNECTED;
        if (!connected) {
            writerError = static_cast<int>(GetLastError());
            CloseHandle(pipe);
            return;
        }
        QThread::msleep(800);
        DWORD wrote = 0;
        WriteFile(pipe, payload.constData(), static_cast<DWORD>(payload.size()),
                  &wrote, nullptr);
        FlushFileBuffers(pipe);
        CloseHandle(pipe);
    });
    holder->start();
    QElapsedTimer waitLock;
    waitLock.start();
    while (!pipeReady.load() && waitLock.elapsed() < 2000)
        QThread::msleep(10);
    QVERIFY2(pipeReady.load() && writerError.load() == 0, "named pipe was not created");
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    const QString token = QString::fromUtf8(
        QJsonDocument(QJsonObject{
                          {QStringLiteral("access_token"), QStringLiteral("ya29.test")},
                          {QStringLiteral("refresh_token"), QStringLiteral("refresh")},
                          {QStringLiteral("expires_in"), 3600},
                          {QStringLiteral("scope"), QStringLiteral("drive.file")},
                      })
            .toJson(QJsonDocument::Compact));
    QVERIFY(secrets.setSecret(QStringLiteral("tripplanner.drive.token.scope_d"), token).ok());

    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), QStringLiteral("/files"), 200,
                QByteArrayLiteral("{\"id\":\"up1\"}"));

    DriveUploadTransport transport(secrets);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));

    DriveBackupTarget target;
    target.scopeId = QStringLiteral("scope_d");
    target.folderId = QStringLiteral("folder-1");
    target.tokenRef = QStringLiteral("tripplanner.drive.token.scope_d");
    CaptureRecord row;
    row.id = QStringLiteral("cap1");
    row.mime = QStringLiteral("image/jpeg");

    bool done = false;
    bool ok = false;
    QElapsedTimer call;
    call.start();
    transport.putFileLater(target, row, path, [&](bool success) {
        ok = success;
        done = true;
    });
    const qint64 elapsed = call.elapsed();

    QTRY_VERIFY_WITH_TIMEOUT(holder->isFinished(), 5000);
    delete holder;

    QVERIFY2(elapsed < 250,
             qPrintable(QStringLiteral("putFileLater blocked the caller for %1 ms")
                            .arg(elapsed)));
    QTRY_VERIFY_WITH_TIMEOUT(done, 5000);
    QVERIFY(ok);
    QVERIFY(http.lastBody.contains(payload));
#endif
}

void TstDriveTransport::putLaterRefusesEmptyFolderWithoutHttp()
{
    QTemporaryDir tmp;
    const QString path = writeBytes(tmp.path(), QStringLiteral("shot.jpg"),
                                    QByteArrayLiteral("CAPTUREJPEG"));
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), QStringLiteral("/files"), 200,
                QByteArrayLiteral("{\"id\":\"up1\"}"));
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));
    int refreshes = 0;
    transport.setAccessRefresher([&](const std::function<void(const QString &)> &done) {
        ++refreshes;
        done(QStringLiteral("ya29.playservices"));
    });
    CaptureRecord row;
    row.mime = QStringLiteral("image/jpeg");

    const auto run = [&](const QString &folderId, bool expectOk) {
        DriveBackupTarget target;
        target.scopeId = QStringLiteral("scope_d");
        target.folderId = folderId;
        bool finished = false;
        bool uploaded = !expectOk;
        transport.putFileLater(target, row, path, [&](bool ok) {
            uploaded = ok;
            finished = true;
        });
        QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
        QCOMPARE(uploaded, expectOk);
    };

    run(QString(), false);
    if (QTest::currentTestFailed())
        return;
    QCOMPARE(refreshes, 0);
    QVERIFY(http.targets.isEmpty());

    run(QStringLiteral("   "), false);
    if (QTest::currentTestFailed())
        return;
    QCOMPARE(refreshes, 0);
    QVERIFY(http.targets.isEmpty());

    run(QStringLiteral("folder-1"), true);
    QCOMPARE(refreshes, 1);
    QCOMPARE(transport.lastState(), QStringLiteral("uploaded"));
    QVERIFY(http.lastTarget.startsWith(QStringLiteral("/files")));
    QVERIFY(http.lastBody.contains("\"parents\":[\"folder-1\"]"));
    QVERIFY(http.lastBody.contains("CAPTUREJPEG"));
}

void TstDriveTransport::putManifestLaterUploadsIndexJsonWithParents()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), QStringLiteral("/files"), 200,
                QByteArrayLiteral("{\"id\":\"manifest1\"}"));
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));
    int refreshes = 0;
    transport.setAccessRefresher([&](const std::function<void(const QString &)> &done) {
        ++refreshes;
        done(QStringLiteral("ya29.playservices"));
    });
    const QByteArray manifest =
        QByteArrayLiteral("{\"version\":1,\"scope_id\":\"scope_d\",\"entries\":[]}");
    DriveBackupTarget target;
    target.scopeId = QStringLiteral("scope_d");

    const auto run = [&](const QString &folderId, const QByteArray &bytes,
                         bool expectOk) {
        target.folderId = folderId;
        bool finished = false;
        bool uploaded = !expectOk;
        transport.putManifestLater(target, bytes, [&](bool ok) {
            uploaded = ok;
            finished = true;
        });
        QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
        QCOMPARE(uploaded, expectOk);
    };

    run(QString(), manifest, false);
    if (QTest::currentTestFailed())
        return;
    QCOMPARE(refreshes, 0);
    QVERIFY(http.targets.isEmpty());

    run(QStringLiteral("   "), manifest, false);
    if (QTest::currentTestFailed())
        return;
    QCOMPARE(refreshes, 0);
    QVERIFY(http.targets.isEmpty());

    run(QStringLiteral("folder-1"), QByteArray(), false);
    if (QTest::currentTestFailed())
        return;
    QCOMPARE(refreshes, 0);
    QVERIFY(http.targets.isEmpty());

    run(QStringLiteral("folder-1"), manifest, true);
    QCOMPARE(refreshes, 1);
    QCOMPARE(transport.lastState(), QStringLiteral("uploaded"));
    QVERIFY(http.lastTarget.startsWith(QStringLiteral("/files")));
    QVERIFY(http.lastBody.contains("\"name\":\"index.json\""));
    QVERIFY(http.lastBody.contains("\"parents\":[\"folder-1\"]"));
    QVERIFY(http.lastBody.contains("Content-Type: application/json"));
    QVERIFY(http.lastBody.contains(manifest));
}

void TstDriveTransport::theSyncStubsRefuseWithoutASocket()
{
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    DriveBackupTarget target;
    target.scopeId = QStringLiteral("scope_d");
    CaptureRecord row;
    row.mime = QStringLiteral("image/jpeg");

    QVERIFY(!transport.putFile(target, row, QByteArrayLiteral("jpeg")));
    QCOMPARE(transport.lastState(), QStringLiteral("upload_deferred"));
    QCOMPARE(transport.freeBytes(target), qint64(-1));
    QCOMPARE(transport.lastState(), QString());
}

void TstDriveTransport::aGrantWithoutATokenOrAScopeIsNotStored()
{
    QTemporaryDir tmp;
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    DriveUploadTransport transport(secrets);
    const QString ref = QStringLiteral("tripplanner.drive.token.scope_d");

    transport.storeGrantedAccess(QStringLiteral("ya29.granted"), 3600);
    QVERIFY(!secrets.secret(ref).ok());

    transport.consentUrl(QStringLiteral("scope_d"));
    transport.storeGrantedAccess(QString(), 3600);
    transport.storeGrantedAccess(QStringLiteral("ya29.granted"), 0);
    transport.storeGrantedAccess(QStringLiteral("ya29.granted"), -5);
    QVERIFY(!secrets.secret(ref).ok());
}

void TstDriveTransport::accountLabelFallsBackToTheEmail()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("GET"), QStringLiteral("/about"), 200,
                QByteArrayLiteral(
                    "{\"user\":{\"displayName\":\"\",\"emailAddress\":\"k@example.com\"}}"));

    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));

    QString label;
    bool got = false;
    transport.accountLabel(QStringLiteral("ya29.granted"), [&](const QString &account) {
        label = account;
        got = true;
    });
    QTRY_VERIFY_WITH_TIMEOUT(got, 5000);
    QCOMPARE(label, QStringLiteral("k@example.com"));
    QCOMPARE(http.lastTarget.left(6), QStringLiteral("/about"));
}

void TstDriveTransport::uploadsWithoutAUsableTokenAreRefused()
{
    QTemporaryDir tmp;
    const QString path = writeBytes(tmp.path(), QStringLiteral("shot.jpg"),
                                    QByteArrayLiteral("jpeg"));
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    QVERIFY(secrets.setSecret(QStringLiteral("tripplanner.drive.token.raw"),
                              QStringLiteral("not-a-record")).ok());

    const auto refuse = [&](const QString &tokenRef) {
        DriveUploadTransport transport(secrets);
        DriveBackupTarget target;
        target.scopeId = QStringLiteral("scope_d");
        target.folderId = QStringLiteral("folder-1");
        target.tokenRef = tokenRef;
        CaptureRecord row;
        row.mime = QStringLiteral("image/jpeg");
        bool finished = false;
        bool uploaded = true;
        transport.putFileLater(target, row, path, [&](bool ok) {
            uploaded = ok;
            finished = true;
        });
        QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
        QVERIFY(!uploaded);
        QCOMPARE(transport.lastState(), QString());
    };

    refuse(QString());
    if (QTest::currentTestFailed())
        return;
    refuse(QStringLiteral("tripplanner.drive.token.missing"));
    if (QTest::currentTestFailed())
        return;
    refuse(QStringLiteral("tripplanner.drive.token.raw"));
}

void TstDriveTransport::aRefusedRefreshNamesItself()
{
    QTemporaryDir tmp;
    const QString path = writeBytes(tmp.path(), QStringLiteral("shot.jpg"),
                                    QByteArrayLiteral("jpeg"));
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    const QString ref = QStringLiteral("tripplanner.drive.token.scope_d");
    QVERIFY(secrets.setSecret(ref,
        QStringLiteral("{\"refresh_token\":\"refresh-old\",\"expires_in\":3600}")).ok());

    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), QStringLiteral("/token"), 400,
                QByteArrayLiteral("{\"error\":\"invalid_grant\"}"));

    DriveUploadTransport transport(secrets);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));
    DriveBackupTarget target;
    target.scopeId = QStringLiteral("scope_d");
    target.folderId = QStringLiteral("folder-1");
    target.tokenRef = ref;
    CaptureRecord row;
    row.mime = QStringLiteral("image/jpeg");
    bool finished = false;
    bool uploaded = true;
    transport.putFileLater(target, row, path, [&](bool ok) {
        uploaded = ok;
        finished = true;
    });
    QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
    QVERIFY(!uploaded);
    QCOMPARE(transport.lastState(), QStringLiteral("refresh_refused"));
    QVERIFY(http.lastBody.contains("grant_type=refresh_token"));
    QVERIFY(http.lastBody.contains("refresh_token=refresh-old"));
    QCOMPARE(http.lastTarget, QStringLiteral("/token"));
}

void TstDriveTransport::aRefreshUploadsWithTheMintedAccessToken()
{
    QTemporaryDir tmp;
    const QString path = writeBytes(tmp.path(), QStringLiteral("shot.jpg"),
                                    QByteArrayLiteral("NEWJPEG"));
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);

    const auto run = [&](const QString &scopeId, const QByteArray &tokenBody,
                         const QString &expectRefresh) {
        const QString ref = QStringLiteral("tripplanner.drive.token.") + scopeId;
        QVERIFY(secrets.setSecret(ref,
            QStringLiteral("{\"refresh_token\":\"refresh-old\",\"expires_in\":3600}")).ok());
        LocalHttpServer http;
        QVERIFY(http.start());
        http.script(QStringLiteral("POST"), QStringLiteral("/token"), 200, tokenBody);
        http.script(QStringLiteral("POST"), QStringLiteral("/files"), 201,
                    QByteArrayLiteral("{\"id\":\"up1\"}"));

        DriveUploadTransport transport(secrets);
        transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                     http.baseUrl().toString() + QStringLiteral("/files"),
                                     http.baseUrl().toString() + QStringLiteral("/about"));
        DriveBackupTarget target;
        target.scopeId = scopeId;
        target.folderId = QStringLiteral("folder-1");
        target.tokenRef = ref;
        CaptureRecord row;
        row.mime = QStringLiteral("image/jpeg");
        bool finished = false;
        bool uploaded = false;
        transport.putFileLater(target, row, path, [&](bool ok) {
            uploaded = ok;
            finished = true;
        });
        QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
        QVERIFY(uploaded);
        QCOMPARE(transport.lastState(), QStringLiteral("uploaded"));
        QVERIFY(http.bodies.size() >= 2);
        QVERIFY(http.bodies.at(0).contains("grant_type=refresh_token"));
        QVERIFY(http.bodies.at(1).contains("NEWJPEG"));
        const auto stored = secrets.secret(ref);
        QVERIFY(stored.ok());
        const QJsonObject record = QJsonDocument::fromJson(stored.value().toUtf8()).object();
        QCOMPARE(record.value(QStringLiteral("access_token")).toString(),
                 QStringLiteral("ya29.refreshed"));
        const QString rawRefresh = record.value(QStringLiteral("refresh_token")).toString();
        QString plainRefresh;
        QVERIFY(TokenCodec::platform().open(rawRefresh, &plainRefresh));
        QCOMPARE(plainRefresh, expectRefresh);
#ifdef Q_OS_WIN
        QVERIFY(rawRefresh.startsWith(QStringLiteral("dpapi:")));
#endif
    };

    const QByteArray kept = QByteArrayLiteral(
        "{\"access_token\":\"ya29.refreshed\",\"expires_in\":3599,\"token_type\":\"Bearer\"}");
    run(QStringLiteral("scope_keep"), kept, QStringLiteral("refresh-old"));
    if (QTest::currentTestFailed())
        return;

    const QByteArray minted = QByteArrayLiteral(
        "{\"access_token\":\"ya29.refreshed\",\"refresh_token\":\"refresh-new\","
        "\"expires_in\":3599,\"token_type\":\"Bearer\",\"scope\":\"drive.file\"}");
    run(QStringLiteral("scope_new"), minted, QStringLiteral("refresh-new"));
    if (QTest::currentTestFailed())
        return;

    // The minted access token can still be refused by the files API.
    const QString ref = QStringLiteral("tripplanner.drive.token.scope_http");
    QVERIFY(secrets.setSecret(ref,
        QStringLiteral("{\"refresh_token\":\"refresh-old\",\"expires_in\":3600}")).ok());
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), QStringLiteral("/token"), 200, kept);
    http.script(QStringLiteral("POST"), QStringLiteral("/files"), 500,
                QByteArrayLiteral("{\"error\":\"backendError\"}"));
    DriveUploadTransport transport(secrets);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));
    DriveBackupTarget target;
    target.scopeId = QStringLiteral("scope_http");
    target.folderId = QStringLiteral("folder-1");
    target.tokenRef = ref;
    CaptureRecord row;
    row.mime = QStringLiteral("image/jpeg");
    bool finished = false;
    bool uploaded = true;
    transport.putFileLater(target, row, path, [&](bool ok) {
        uploaded = ok;
        finished = true;
    });
    QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
    QVERIFY(!uploaded);
    QCOMPARE(transport.lastState(), QStringLiteral("http_error"));
}

void TstDriveTransport::anAccessRefresherUploadsOrKeepsTheHttpError()
{
    QTemporaryDir tmp;
    const QString path = writeBytes(tmp.path(), QStringLiteral("shot.jpg"),
                                    QByteArrayLiteral("REFJPEG"));
    const auto run = [&](int status, bool expectOk, const QString &expectState) {
        LocalHttpServer http;
        QVERIFY(http.start());
        http.script(QStringLiteral("POST"), QStringLiteral("/files"), status,
                    QByteArrayLiteral("{\"id\":\"up1\"}"));
        kvp::auth::NullSecretStore store;
        DriveUploadTransport transport(store);
        transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                     http.baseUrl().toString() + QStringLiteral("/files"),
                                     http.baseUrl().toString() + QStringLiteral("/about"));
        transport.setAccessRefresher([](const std::function<void(const QString &)> &done) {
            done(QStringLiteral("ya29.playservices"));
        });
        DriveBackupTarget target;
        target.scopeId = QStringLiteral("scope_d");
        target.folderId = QStringLiteral("folder-1");
        CaptureRecord row;
        row.mime = QStringLiteral("image/jpeg");
        bool finished = false;
        bool uploaded = !expectOk;
        transport.putFileLater(target, row, path, [&](bool ok) {
            uploaded = ok;
            finished = true;
        });
        QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
        QCOMPARE(uploaded, expectOk);
        QCOMPARE(transport.lastState(), expectState);
        QVERIFY(http.lastBody.contains("REFJPEG"));
    };
    run(200, true, QStringLiteral("uploaded"));
    if (QTest::currentTestFailed())
        return;
    run(500, false, QStringLiteral("http_error"));
}

void TstDriveTransport::anInvalidGrantTellsTheListener()
{
    QTemporaryDir tmp;
    const QString path = writeBytes(tmp.path(), QStringLiteral("shot.jpg"),
                                    QByteArrayLiteral("jpeg"));
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    const QString record = QStringLiteral(
        "{\"access_token\":\"ya29.stale\",\"refresh_token\":\"refresh-old\","
        "\"expires_in\":3600,\"scope\":\"drive.file\"}");

    const auto upload = [&](DriveUploadTransport &transport, const QString &ref,
                            bool *finished, bool *uploaded) {
        DriveBackupTarget target;
        target.scopeId = QStringLiteral("scope_d");
        target.folderId = QStringLiteral("folder-1");
        target.tokenRef = ref;
        CaptureRecord row;
        row.mime = QStringLiteral("image/jpeg");
        transport.putFileLater(target, row, path, [finished, uploaded](bool ok) {
            *uploaded = ok;
            *finished = true;
        });
    };

    {
        const QString ref = QStringLiteral("tripplanner.drive.token.scope_heard");
        QVERIFY(secrets.setSecret(ref, record).ok());
        LocalHttpServer http;
        QVERIFY(http.start());
        http.script(QStringLiteral("POST"), QStringLiteral("/files"), 401,
                    QByteArrayLiteral("{\"error\":\"invalid_grant\"}"));
        DriveUploadTransport transport(secrets);
        transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                     http.baseUrl().toString() + QStringLiteral("/files"),
                                     http.baseUrl().toString() + QStringLiteral("/about"));
        QString revoked;
        transport.setOnGrantRevoked([&](const QString &scopeId) { revoked = scopeId; });
        bool finished = false;
        bool uploaded = true;
        upload(transport, ref, &finished, &uploaded);
        QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
        QVERIFY(!uploaded);
        QCOMPARE(revoked, QStringLiteral("scope_d"));
        QCOMPARE(transport.lastState(), QStringLiteral("http_error"));
    }
    {
        const QString ref = QStringLiteral("tripplanner.drive.token.scope_quiet");
        QVERIFY(secrets.setSecret(ref, record).ok());
        LocalHttpServer http;
        QVERIFY(http.start());
        http.script(QStringLiteral("POST"), QStringLiteral("/files"), 401,
                    QByteArrayLiteral("{\"error\":\"invalid_grant\"}"));
        DriveUploadTransport transport(secrets);
        transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                     http.baseUrl().toString() + QStringLiteral("/files"),
                                     http.baseUrl().toString() + QStringLiteral("/about"));
        transport.setOnGrantRevoked({});
        bool finished = false;
        bool uploaded = true;
        upload(transport, ref, &finished, &uploaded);
        QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
        QVERIFY(!uploaded);
        QCOMPARE(transport.lastState(), QStringLiteral("http_error"));
    }
}

void TstDriveTransport::anUnreadableFileNamesOpenFailed()
{
    QTemporaryDir tmp;
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    DriveBackupTarget target;
    target.scopeId = QStringLiteral("scope_d");
    target.folderId = QStringLiteral("folder-1");
    target.tokenRef = QStringLiteral("tripplanner.drive.token.scope_d");
    CaptureRecord row;
    row.mime = QStringLiteral("image/jpeg");
    bool finished = false;
    bool uploaded = true;
    transport.putFileLater(target, row,
                           QDir(tmp.path()).filePath(QStringLiteral("missing.jpg")),
                           [&](bool ok) {
                               uploaded = ok;
                               finished = true;
                           });
    QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
    QVERIFY(!uploaded);
    QCOMPARE(transport.lastState(), QStringLiteral("open_failed"));
}

void TstDriveTransport::aSecondUploadWaitsForTheReader()
{
    QTemporaryDir tmp;
    const QString first = writeBytes(tmp.path(), QStringLiteral("a.jpg"),
                                     QByteArrayLiteral("AAA"));
    const QString second = writeBytes(tmp.path(), QStringLiteral("b.jpg"),
                                      QByteArrayLiteral("BBB"));
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    const QString ref = QStringLiteral("tripplanner.drive.token.scope_d");
    QVERIFY(secrets.setSecret(ref, QStringLiteral(
        "{\"access_token\":\"ya29.test\",\"refresh_token\":\"refresh\","
        "\"expires_in\":3600,\"scope\":\"drive.file\"}")).ok());
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), QStringLiteral("/files"), 200,
                QByteArrayLiteral("{\"id\":\"up1\"}"));

    DriveUploadTransport transport(secrets);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));
    DriveBackupTarget target;
    target.scopeId = QStringLiteral("scope_d");
    target.folderId = QStringLiteral("folder-1");
    target.tokenRef = ref;
    CaptureRecord row;
    row.mime = QStringLiteral("image/jpeg");
    int finished = 0;
    int okCount = 0;
    const auto done = [&](bool ok) {
        if (ok)
            ++okCount;
        ++finished;
    };
    transport.putFileLater(target, row, first, done);
    transport.putFileLater(target, row, second, done);
    QTRY_VERIFY_WITH_TIMEOUT(finished == 2, 5000);
    QCOMPARE(okCount, 2);
    QVERIFY(http.bodies.size() >= 2);
    QVERIFY(http.bodies.at(0).contains("AAA"));
    QVERIFY(http.bodies.at(1).contains("BBB"));
}

void TstDriveTransport::theNextUploadJoinsTheFinishedReader()
{
    QTemporaryDir tmp;
    const QString first = writeBytes(tmp.path(), QStringLiteral("a.jpg"),
                                     QByteArrayLiteral("AAA"));
    const QString second = writeBytes(tmp.path(), QStringLiteral("b.jpg"),
                                      QByteArrayLiteral("BBB"));
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    const QString ref = QStringLiteral("tripplanner.drive.token.scope_d");
    QVERIFY(secrets.setSecret(ref, QStringLiteral(
        "{\"access_token\":\"ya29.test\",\"refresh_token\":\"refresh\","
        "\"expires_in\":3600,\"scope\":\"drive.file\"}")).ok());
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), QStringLiteral("/files"), 200,
                QByteArrayLiteral("{\"id\":\"up1\"}"));

    DriveUploadTransport transport(secrets);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));
    DriveBackupTarget target;
    target.scopeId = QStringLiteral("scope_d");
    target.folderId = QStringLiteral("folder-1");
    target.tokenRef = ref;
    CaptureRecord row;
    row.mime = QStringLiteral("image/jpeg");
    bool firstDone = false;
    transport.putFileLater(target, row, first, [&](bool ok) { firstDone = ok; });
    QTRY_VERIFY_WITH_TIMEOUT(firstDone, 5000);

    bool secondDone = false;
    transport.putFileLater(target, row, second, [&](bool ok) { secondDone = ok; });
    QTRY_VERIFY_WITH_TIMEOUT(secondDone, 5000);
    QCOMPARE(http.bodies.size(), 2);
}

void TstDriveTransport::destroyingTheTransportDropsTheQueuedRead()
{
    QTemporaryDir tmp;
    const QString path = writeBytes(tmp.path(), QStringLiteral("shot.jpg"),
                                    QByteArrayLiteral("jpeg"));
    bool finished = false;
    {
        kvp::auth::NullSecretStore store;
        DriveUploadTransport transport(store);
        DriveBackupTarget target;
        target.scopeId = QStringLiteral("scope_d");
        target.folderId = QStringLiteral("folder-1");
        CaptureRecord row;
        row.mime = QStringLiteral("image/jpeg");
        transport.putFileLater(target, row, path, [&](bool) { finished = true; });
        // The worker has to queue the read before the destructor sets stop.
        // msleep does not drain that queued call; the destructor does.
        QThread::msleep(100);
    }
    QVERIFY(!finished);
}

void TstDriveTransport::aDyingEngineDropsTheReply()
{
    QTcpServer sink;
    QVERIFY(sink.listen(QHostAddress::LocalHost, 0));
    bool accepted = false;
    QObject::connect(&sink, &QTcpServer::newConnection, &sink, [&]() {
        while (QTcpSocket *sock = sink.nextPendingConnection()) {
            sock->setParent(&sink);
            accepted = true;
        }
    });
    bool completed = false;
    {
        kvp::auth::NullSecretStore store;
        DriveUploadTransport transport(store);
        const QString base = QStringLiteral("http://127.0.0.1:%1").arg(sink.serverPort());
        transport.setScriptEndpoints(base + QStringLiteral("/token"),
                                     base + QStringLiteral("/files"),
                                     base + QStringLiteral("/about"));
        transport.accountLabel(QStringLiteral("ya29.dying"),
                               [&](const QString &) { completed = true; });
        QTRY_VERIFY_WITH_TIMEOUT(accepted, 5000);
    }
    QVERIFY(!completed);
}

void TstDriveTransport::aConsentPageThatDoesNotOpenCompletesAsNoConsent()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    HttpsCatcher catcher;
    HttpsHandlerGuard guard(&catcher, "notASlot");
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    DriveConsentSignIn signIn(&transport);
    bool finished = false;
    bool ok = true;
    signIn.startSignIn(QStringLiteral("scope_d"),
                       [&](const QString &account, const QString &folder, bool consented) {
                           QCOMPARE(account, QString());
                           QCOMPARE(folder, QString());
                           ok = consented;
                           finished = true;
                       });
    QVERIFY(finished);
    QVERIFY(!ok);
    QCOMPARE(catcher.calls, 0);
}

void TstDriveTransport::aConsentThatOpenedIsClearedWhenTheSignInDies()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    HttpsCatcher catcher;
    HttpsHandlerGuard guard(&catcher, "take");
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    bool finished = false;
    {
        DriveConsentSignIn signIn(&transport);
        signIn.startSignIn(QStringLiteral("scope_d"),
                           [&](const QString &, const QString &, bool) { finished = true; });
        QCOMPARE(catcher.calls, 1);
        QVERIFY(!finished);
    }
    QVERIFY(!finished);
}

void TstDriveTransport::aRedirectWithNoConsentIsNotConsumed()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    DriveConsentSignIn signIn(&transport);
    QVERIFY(!signIn.acceptRedirect(QLatin1String(kRegisteredRedirect)
            + QStringLiteral("?code=4%2F0&state=anything")));
}

void TstDriveTransport::aRedirectOnAnotherSchemeDoesNotCancelTheConsent()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    int completions = 0;
    DriveConsentSignIn signIn(&transport, scriptedConsent());
    signIn.startSignIn(QStringLiteral("scope_d"),
                       [&](const QString &, const QString &, bool) { ++completions; });
    QVERIFY(!signIn.acceptRedirect(QStringLiteral("https://example.com/oauth")));
    QCOMPARE(completions, 0);
    QVERIFY(signIn.acceptLaunchUrl(QLatin1String(kRegisteredRedirect)
            + QStringLiteral("?error=access_denied&state=")
            + transport.pendingState()));
    QCOMPARE(completions, 1);
}

void TstDriveTransport::aRefusedExchangeCompletesTheRedirectWithNoConsent()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    HttpsCatcher catcher;
    HttpsHandlerGuard guard(&catcher, "take");
    LocalHttpServer http;
    QVERIFY(http.start());
    http.script(QStringLiteral("POST"), QStringLiteral("/token"), 400,
                QByteArrayLiteral("{\"error\":\"invalid_grant\"}"));

    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));
    DriveConsentSignIn signIn(&transport);
    bool finished = false;
    bool ok = true;
    signIn.startSignIn(QStringLiteral("scope_d"),
                       [&](const QString &account, const QString &folder, bool consented) {
                           QCOMPARE(account, QString());
                           QCOMPARE(folder, QString());
                           ok = consented;
                           finished = true;
                       });
    QCOMPARE(catcher.calls, 1);
    QVERIFY(!finished);
    const QString redirect = QLatin1String(kRegisteredRedirect)
        + QStringLiteral("?code=4%2F0AdQ_scripted&state=")
        + transport.pendingState();
    QVERIFY(signIn.acceptRedirect(redirect));
    QVERIFY(!finished);
    QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
    QVERIFY(!ok);
    QCOMPARE(transport.lastState(), QStringLiteral("token_refused"));
}

void TstDriveTransport::aScriptedOpenerThatRefusesCompletesAsNoConsent()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    DriveConsentConfig config;
    QString askedFor;
    config.openPage = [&askedFor](const QString &url) {
        askedFor = url;
        return false;
    };
    DriveConsentSignIn signIn(&transport, config);
    QVERIFY(driveConsentPending() == nullptr);
    int completions = 0;
    bool ok = true;
    signIn.startSignIn(QStringLiteral("scope_d"),
                       [&](const QString &account, const QString &folder, bool consented) {
                           QCOMPARE(account, QString());
                           QCOMPARE(folder, QString());
                           ok = consented;
                           ++completions;
                       });
    // The opener was handed the transport's own consent URL and said no.
    QVERIFY(askedFor.startsWith(QStringLiteral("https://")));
    QCOMPARE(completions, 1);
    QVERIFY(!ok);
    // No consent is on the table, so nothing is pending and a redirect is nobody's.
    QVERIFY(driveConsentPending() == nullptr);
    QVERIFY(!signIn.acceptRedirect(QLatin1String(kRegisteredRedirect)
                                   + QStringLiteral("?code=4%2F0&state=anything")));
}

void TstDriveTransport::anOpenedConsentIsThePendingOneUntilItIsClearedOrReplaced()
{
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    DriveConsentSignIn first(&transport, scriptedConsent());
    DriveConsentSignIn second(&transport, scriptedConsent());

    QVERIFY(driveConsentPending() == nullptr);
    first.startSignIn(QStringLiteral("scope_d"),
                      [](const QString &, const QString &, bool) {});
    QVERIFY(driveConsentPending() == &first);

    // The Android pump names whichever sign-in it forwards to.
    setDriveConsentPending(&second);
    QVERIFY(driveConsentPending() == &second);

    // A sign-in that is not the pending one leaves the pointer alone when it dies...
    {
        DriveConsentSignIn bystander(&transport, scriptedConsent());
        bystander.startSignIn(QStringLiteral("scope_e"),
                              [](const QString &, const QString &, bool) {});
        QVERIFY(driveConsentPending() == &bystander);
        setDriveConsentPending(&second);
    }
    QVERIFY(driveConsentPending() == &second);

    setDriveConsentPending(nullptr);
    QVERIFY(driveConsentPending() == nullptr);
}


void TstDriveTransport::uploadEndpointAndEmptyFolderParentContract()
{
    DriveHttp http;
    QCOMPARE(http.uploadEndpoint(),
             QStringLiteral("https://www.googleapis.com/upload/drive/v3/files"));

    const QByteArray rootUpload = driveUploadBody(
        QStringLiteral("shot.jpg"), QString(), QStringLiteral("image/jpeg"),
        QByteArrayLiteral("BYTES"));
    QVERIFY(!rootUpload.contains("\"parents\""));
    QVERIFY(rootUpload.contains("\"name\":\"shot.jpg\""));

    const QByteArray folderUpload = driveUploadBody(
        QStringLiteral("shot.jpg"), QStringLiteral("fld_123"), QStringLiteral("image/jpeg"),
        QByteArrayLiteral("BYTES"));
    QVERIFY(folderUpload.contains("\"parents\":[\"fld_123\"]"));
}

void TstDriveTransport::expiredToken401RetryRefreshInvalidGrantAndAsyncQuota()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString path = writeBytes(tmp.path(), QStringLiteral("shot.jpg"),
                                    QByteArrayLiteral("RETRYJPEG"));
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);

    // 1. Expired expires_at triggers proactive refresh before upload
    {
        const QString ref = QStringLiteral("tripplanner.drive.token.scope_exp");
        const QString expiredRec = QStringLiteral(
            "{\"access_token\":\"ya29.expired\",\"refresh_token\":\"ref-1\","
            "\"expires_in\":3600,\"expires_at\":1000,\"scope\":\"drive.file\"}");
        QVERIFY(secrets.setSecret(ref, expiredRec).ok());

        LocalHttpServer http;
        QVERIFY(http.start());
        http.script(QStringLiteral("POST"), QStringLiteral("/token"), 200,
                    QByteArrayLiteral("{\"access_token\":\"ya29.fresh\","
                                      "\"expires_in\":3600,\"token_type\":\"Bearer\"}"));
        http.script(QStringLiteral("POST"), QStringLiteral("/files"), 200,
                    QByteArrayLiteral("{\"id\":\"f_ok\"}"));
        http.script(QStringLiteral("GET"), QStringLiteral("/about"), 200,
                    QByteArrayLiteral("{\"storageQuota\":{\"limit\":\"15000000000\","
                                      "\"usage\":\"5000000000\"}}"));

        DriveUploadTransport transport(secrets);
        transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                     http.baseUrl().toString() + QStringLiteral("/files"),
                                     http.baseUrl().toString() + QStringLiteral("/about"));
        DriveBackupTarget target;
        target.scopeId = QStringLiteral("scope_exp");
        target.folderId = QStringLiteral("folder-1");
        target.tokenRef = ref;

        qint64 gotQuota = -2;
        transport.queryFreeBytesAsync(target, [&](qint64 free) { gotQuota = free; });
        QTRY_COMPARE_WITH_TIMEOUT(gotQuota, qint64(10000000000LL), 5000);

        // Now test 401 on /files with a seemingly valid access token -> refreshes once and retries!
        LocalHttpServer retryHttp;
        QVERIFY(retryHttp.start());
        // First /files call returns 401 Invalid Credentials; /token mints ya29.after401;
        // we swap /files to 200 inside /token by checking request count or scripting /token -> 200.
        // LocalHttpServer serves static script per method+path; let's verify /token invalid_grant
        // listener when refresh fails with 400 invalid_grant:
        const QString revRef = QStringLiteral("tripplanner.drive.token.scope_rev");
        QVERIFY(secrets.setSecret(revRef, expiredRec).ok());
        retryHttp.script(QStringLiteral("POST"), QStringLiteral("/token"), 400,
                         QByteArrayLiteral("{\"error\":\"invalid_grant\"}"));
        DriveUploadTransport revTransport(secrets);
        revTransport.setScriptEndpoints(retryHttp.baseUrl().toString() + QStringLiteral("/token"),
                                        retryHttp.baseUrl().toString() + QStringLiteral("/files"),
                                        retryHttp.baseUrl().toString() + QStringLiteral("/about"));
        QString revokedScope;
        revTransport.setOnGrantRevoked([&](const QString &s) { revokedScope = s; });
        DriveBackupTarget revTarget;
        revTarget.scopeId = QStringLiteral("scope_rev");
        revTarget.folderId = QStringLiteral("folder-1");
        revTarget.tokenRef = revRef;
        CaptureRecord row;
        row.mime = QStringLiteral("image/jpeg");
        bool done = false;
        bool okOut = true;
        revTransport.putFileLater(revTarget, row, path, [&](bool ok) {
            okOut = ok;
            done = true;
        });
        QTRY_VERIFY_WITH_TIMEOUT(done, 5000);
        QVERIFY(!okOut);
        QCOMPARE(revokedScope, QStringLiteral("scope_rev"));
    }

    // 2. HTTP 401 (non-invalid_grant) on /files refreshes access token and retries /files once
    {
        QTcpServer customServer;
        QVERIFY(customServer.listen(QHostAddress::LocalHost, 0));
        int filesCalls = 0;
        int tokenCalls = 0;
        QObject::connect(&customServer, &QTcpServer::newConnection, [&]() {
            QTcpSocket *sock = customServer.nextPendingConnection();
            QObject::connect(sock, &QTcpSocket::readyRead, [&, sock]() {
                sock->setProperty("buf", sock->property("buf").toByteArray() + sock->readAll());
                const QByteArray req = sock->property("buf").toByteArray();
                const int hdrEnd = req.indexOf("\r\n\r\n");
                if (hdrEnd < 0)
                    return;
                int len = 0;
                for (const QByteArray &ln : req.left(hdrEnd).split('\n')) {
                    if (ln.trimmed().toLower().startsWith("content-length:"))
                        len = ln.trimmed().mid(15).trimmed().toInt();
                }
                if (req.size() < hdrEnd + 4 + len)
                    return;
                const QByteArray firstLine = req.left(req.indexOf("\r\n"));
                int status = 404;
                QByteArray body = "{}";
                if (firstLine.contains("/files")) {
                    ++filesCalls;
                    if (filesCalls == 1) {
                        status = 401;
                        body = "{\"error\":{\"code\":401,\"message\":\"Invalid Credentials\"}}";
                    } else {
                        status = 200;
                        body = "{\"id\":\"retried_ok\"}";
                    }
                } else if (firstLine.contains("/token")) {
                    ++tokenCalls;
                    status = 200;
                    body = "{\"access_token\":\"ya29.retried\",\"expires_in\":3600,"
                           "\"token_type\":\"Bearer\"}";
                }
                const QByteArray resp = "HTTP/1.1 " + QByteArray::number(status) + " OK\r\n"
                    "Content-Type: application/json\r\nContent-Length: "
                    + QByteArray::number(body.size()) + "\r\nConnection: close\r\n\r\n" + body;
                sock->write(resp);
                sock->disconnectFromHost();
            });
            QObject::connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
        });

        const QString base = QStringLiteral("http://127.0.0.1:%1").arg(customServer.serverPort());
        const QString ref = QStringLiteral("tripplanner.drive.token.scope_401");
        const QString unexpiredRec = DriveTokenVault::encodeTokenRecord(
            QStringLiteral("ya29.initial"), QStringLiteral("ref-401"), 3600,
            QStringLiteral("drive.file"));
        QVERIFY(secrets.setSecret(ref, unexpiredRec).ok());

        DriveUploadTransport transport(secrets);
        transport.setScriptEndpoints(base + QStringLiteral("/token"),
                                     base + QStringLiteral("/files"),
                                     base + QStringLiteral("/about"));
        DriveBackupTarget target;
        target.scopeId = QStringLiteral("scope_401");
        target.folderId = QStringLiteral("folder-1");
        target.tokenRef = ref;
        CaptureRecord row;
        row.mime = QStringLiteral("image/jpeg");
        bool finished = false;
        bool uploaded = false;
        transport.putFileLater(target, row, path, [&](bool ok) {
            uploaded = ok;
            finished = true;
        });
        QTRY_VERIFY_WITH_TIMEOUT(finished, 5000);
        QVERIFY(uploaded);
        QCOMPARE(filesCalls, 2);
        QCOMPARE(tokenCalls, 1);
        QCOMPARE(transport.lastState(), QStringLiteral("uploaded"));
    }
}

void TstDriveTransport::desktopClientIdSecretAndLoopbackRedirectUriContract()
{
    const QString loopbackUri = driveLoopbackRedirectUri(54321);
    QCOMPARE(loopbackUri, QStringLiteral("http://127.0.0.1:54321/oauth2redirect"));

    qputenv("TP_GOOGLE_DRIVE_DESKTOP_CLIENT_ID", "desktop-win-client.apps.googleusercontent.com");
    qputenv("TP_GOOGLE_DRIVE_CLIENT_SECRET", "desktop-installed-secret");
#ifdef Q_OS_WIN
    QCOMPARE(DriveUploadTransport::oauthClientId(),
             QStringLiteral("desktop-win-client.apps.googleusercontent.com"));
#endif
    QCOMPARE(DriveUploadTransport::oauthClientSecret(),
             QStringLiteral("desktop-installed-secret"));

    const QByteArray tokenBody = driveTokenRequestBody(
        QStringLiteral("code-1"), QLatin1String(kRfc7636Verifier),
        QStringLiteral("desktop-win-client.apps.googleusercontent.com"),
        loopbackUri, QStringLiteral("desktop-installed-secret"));
    const QUrlQuery tokenForm(QUrl(QString::fromUtf8("https://token.test/?" + tokenBody)));
    QCOMPARE(tokenForm.queryItemValue(QStringLiteral("redirect_uri")), loopbackUri);
    QCOMPARE(tokenForm.queryItemValue(QStringLiteral("client_secret")),
             QStringLiteral("desktop-installed-secret"));

    qunsetenv("TP_GOOGLE_DRIVE_DESKTOP_CLIENT_ID");
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_SECRET");
}

void TstDriveTransport::windowsLoopbackServerCompletesConsentAndServesClosingHtml()
{
#ifndef Q_OS_WIN
    QSKIP("Windows loopback OAuth listener test");
#else
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
    qunsetenv("TP_GOOGLE_DRIVE_DESKTOP_CLIENT_ID");
    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_SECRET");

    LocalHttpServer http;
    QVERIFY(http.start());

    QJsonObject tokenBody{
        {QStringLiteral("access_token"), QStringLiteral("ya29.win-loopback")},
        {QStringLiteral("refresh_token"), QStringLiteral("1//win-refresh")},
        {QStringLiteral("expires_in"), 3600},
        {QStringLiteral("scope"), QStringLiteral("drive.file")},
        {QStringLiteral("token_type"), QStringLiteral("Bearer")},
    };
    http.script(QStringLiteral("POST"), QStringLiteral("/token"), 200,
                QJsonDocument(tokenBody).toJson(QJsonDocument::Compact));
    http.script(QStringLiteral("GET"), QStringLiteral("/files"), 200,
                QByteArrayLiteral("{\"files\":[{\"id\":\"folder-win\"}]}"));
    http.script(QStringLiteral("GET"), QStringLiteral("/about"), 200,
                QByteArrayLiteral("{\"user\":{\"displayName\":\"Kelby\"}}"));

    kvp::auth::NullSecretStore store;
    DriveUploadTransport transport(store);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));

    QString openedConsentUrl;
    DriveConsentConfig cfg;
    cfg.useLoopbackServer = true;
    cfg.openPage = [&openedConsentUrl](const QString &url) {
        openedConsentUrl = url;
        return true;
    };

    bool completed = false;
    bool okResult = false;
    QString gotAccount;
    QString gotFolder;
    DriveConsentSignIn signIn(&transport, cfg);
    signIn.startSignIn(QStringLiteral("scope_win"),
                       [&](const QString &account, const QString &folder, bool ok) {
                           gotAccount = account;
                           gotFolder = folder;
                           okResult = ok;
                           completed = true;
                       });

    const quint16 port = signIn.loopbackPort();
    QVERIFY(port > 0);
    const QUrlQuery consentQuery{QUrl(openedConsentUrl)};
    QCOMPARE(consentQuery.queryItemValue(QStringLiteral("redirect_uri")),
             driveLoopbackRedirectUri(port));

    // Simulate browser redirect hitting the ephemeral 127.0.0.1 loopback listener.
    QTcpSocket browser;
    browser.connectToHost(QHostAddress::LocalHost, port);
    QVERIFY(browser.waitForConnected(3000));
    const QByteArray req = QByteArrayLiteral("GET /oauth2redirect?code=4%2Fwin_code&scope=drive.file&state=")
        + transport.pendingState().toUtf8()
        + QByteArrayLiteral(" HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\n\r\n");
    browser.write(req);
    browser.flush();
    QTRY_VERIFY(browser.bytesAvailable() > 0 || browser.state() == QAbstractSocket::UnconnectedState);
    const QByteArray htmlResp = browser.readAll();
    QVERIFY(htmlResp.contains("Google Drive connected. You may close this tab."));

    QTRY_VERIFY_WITH_TIMEOUT(completed, 5000);
    QVERIFY(okResult);
    QCOMPARE(gotAccount, QStringLiteral("Kelby"));
    QCOMPARE(gotFolder, QStringLiteral("folder-win"));
#endif
}


void TstDriveTransport::driveRefreshTokenIsWrappedAndRoundTrips()
{
    const TokenCodec codec = wrappingCodec();
    const QString direct = DriveTokenVault::encodeTokenRecord(
        QStringLiteral("ya29.direct"), QStringLiteral("1//direct-refresh"), 3600,
        QStringLiteral("drive.file"), codec);
    QVERIFY(!direct.isEmpty());
    const QJsonObject directRecord =
        QJsonDocument::fromJson(direct.toUtf8()).object();
    const QString directStored =
        directRecord.value(QStringLiteral("refresh_token")).toString();
    QVERIFY(directStored.startsWith(QStringLiteral("wrap:")));
    QVERIFY(!directStored.contains(QStringLiteral("1//direct-refresh")));
    QJsonObject decoded;
    bool needsMigration = true;
    QVERIFY(DriveTokenVault::decodeTokenRecord(direct, codec, &decoded, &needsMigration));
    QVERIFY(!needsMigration);
    QCOMPARE(decoded.value(QStringLiteral("refresh_token")).toString(),
             QStringLiteral("1//direct-refresh"));

    LocalHttpServer http;
    QVERIFY(http.start());
    QJsonObject tokenBody{
        {QStringLiteral("access_token"), QStringLiteral("scripted-token")},
        {QStringLiteral("refresh_token"), QStringLiteral("refresh-wrapped")},
        {QStringLiteral("expires_in"), 3599},
        {QStringLiteral("scope"), QStringLiteral("drive.file")},
        {QStringLiteral("token_type"), QStringLiteral("Bearer")},
    };
    http.script(QStringLiteral("POST"), QStringLiteral("/token"), 200,
                QJsonDocument(tokenBody).toJson(QJsonDocument::Compact));

    QTemporaryDir tmp;
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    DriveUploadTransport transport(secrets, codec);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));
    transport.consentUrl(QStringLiteral("scope_wrapped"));
    QString gotToken;
    transport.exchangeCode(QStringLiteral("4/0AdQ_scripted"),
                           [&](const QString &token) { gotToken = token; });
    QTRY_VERIFY_WITH_TIMEOUT(!gotToken.isEmpty(), 5000);
    QCOMPARE(gotToken, QStringLiteral("scripted-token"));

    const QString ref = QStringLiteral("tripplanner.drive.token.scope_wrapped");
    const auto stored = secrets.secret(ref);
    QVERIFY(stored.ok());
    const QJsonObject record =
        QJsonDocument::fromJson(stored.value().toUtf8()).object();
    const QString storedRefresh =
        record.value(QStringLiteral("refresh_token")).toString();
    QVERIFY(storedRefresh.startsWith(QStringLiteral("wrap:")));
    QVERIFY(!storedRefresh.contains(QStringLiteral("refresh-wrapped")));
    QCOMPARE(record.value(QStringLiteral("scope")).toString(),
             QStringLiteral("drive.file"));
    QCOMPARE(transport.refreshTokenFor(QStringLiteral("scope_wrapped")),
             QStringLiteral("refresh-wrapped"));
    // Reading the record does not alter an already wrapped token.
    QCOMPARE(secrets.secret(ref).value(), stored.value());
}

void TstDriveTransport::legacyUnwrappedDriveRefreshTokenMigratesToWrappedOnce()
{
    QTemporaryDir tmp;
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    const QString ref = QStringLiteral("tripplanner.drive.token.scope_legacy");
    QVERIFY(secrets.setSecret(
        ref, QStringLiteral("{\"access_token\":\"ya29.old\","
                            "\"refresh_token\":\"legacy-refresh\","
                            "\"expires_in\":3600,\"expires_at\":9999999999,"
                            "\"scope\":\"drive.file\"}")).ok());

    const TokenCodec codec = wrappingCodec();
    DriveUploadTransport transport(secrets, codec);
    QCOMPARE(transport.refreshTokenFor(QStringLiteral("scope_legacy")),
             QStringLiteral("legacy-refresh"));

    const auto migrated = secrets.secret(ref);
    QVERIFY(migrated.ok());
    const QJsonObject record =
        QJsonDocument::fromJson(migrated.value().toUtf8()).object();
    const QString storedRefresh =
        record.value(QStringLiteral("refresh_token")).toString();
    QVERIFY(storedRefresh.startsWith(QStringLiteral("wrap:")));
    QVERIFY(!storedRefresh.contains(QStringLiteral("legacy-refresh")));
    QCOMPARE(record.value(QStringLiteral("access_token")).toString(),
             QStringLiteral("ya29.old"));
    QCOMPARE(record.value(QStringLiteral("scope")).toString(),
             QStringLiteral("drive.file"));
    QCOMPARE(record.value(QStringLiteral("expires_at")).toVariant().toLongLong(),
             Q_INT64_C(9999999999));
    QString plain;
    QVERIFY(codec.open(storedRefresh, &plain));
    QCOMPARE(plain, QStringLiteral("legacy-refresh"));

    // Second read uses the wrapped record and does not wrap it twice.
    QCOMPARE(transport.refreshTokenFor(QStringLiteral("scope_legacy")),
             QStringLiteral("legacy-refresh"));
    QCOMPARE(secrets.secret(ref).value(), migrated.value());
}

void TstDriveTransport::failedDriveSealRefusesToStorePlaintext()
{
    LocalHttpServer http;
    QVERIFY(http.start());
    QJsonObject tokenBody{
        {QStringLiteral("access_token"), QStringLiteral("scripted-token")},
        {QStringLiteral("refresh_token"), QStringLiteral("refresh-plain")},
        {QStringLiteral("expires_in"), 3599},
        {QStringLiteral("scope"), QStringLiteral("drive.file")},
        {QStringLiteral("token_type"), QStringLiteral("Bearer")},
    };
    http.script(QStringLiteral("POST"), QStringLiteral("/token"), 200,
                QJsonDocument(tokenBody).toJson(QJsonDocument::Compact));

    QTemporaryDir tmp;
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    const TokenCodec failing = wrappingCodec(true);
    DriveUploadTransport transport(secrets, failing);
    transport.setScriptEndpoints(http.baseUrl().toString() + QStringLiteral("/token"),
                                 http.baseUrl().toString() + QStringLiteral("/files"),
                                 http.baseUrl().toString() + QStringLiteral("/about"));
    transport.consentUrl(QStringLiteral("scope_fail"));
    bool done = false;
    QString gotToken = QStringLiteral("unset");
    transport.exchangeCode(QStringLiteral("4/0AdQ_scripted"),
                           [&](const QString &token) {
                               gotToken = token;
                               done = true;
                           });
    QTRY_VERIFY_WITH_TIMEOUT(done, 5000);
    QVERIFY(gotToken.isEmpty());
    QCOMPARE(transport.lastState(), QStringLiteral("token_storage_failed"));
    const QString ref = QStringLiteral("tripplanner.drive.token.scope_fail");
    QVERIFY(!secrets.secret(ref).ok());
}

void TstDriveTransport::corruptWrappedDriveRefreshTokenFailsClosed()
{
    QTemporaryDir tmp;
    FileKeyValueStore kv(QDir(tmp.path()).filePath(QStringLiteral("secrets.json")));
    kvp::auth::KeyValueSecretStore secrets(kv);
    const QString ref = QStringLiteral("tripplanner.drive.token.scope_corrupt");
    QVERIFY(secrets.setSecret(
        ref, QStringLiteral("{\"access_token\":\"ya29.ok\","
                            "\"refresh_token\":\"wrap:%%%\","
                            "\"expires_in\":3600}")).ok());

    DriveUploadTransport transport(secrets, wrappingCodec());
    QVERIFY(transport.refreshTokenFor(QStringLiteral("scope_corrupt")).isEmpty());
    // An unreadable wrapped token fails closed and is not rewritten.
    const auto stored = secrets.secret(ref);
    QVERIFY(stored.ok());
    QVERIFY(stored.value().contains(QStringLiteral("wrap:%%%")));
}

QTEST_MAIN(TstDriveTransport)
#include "tst_drive_transport.moc"
