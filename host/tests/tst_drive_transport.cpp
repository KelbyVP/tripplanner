// The Drive consent seam. The Android client Kelby registered for
// com.kelbyvp.tripplanner is baked in as the default, the environment name
// TP_GOOGLE_DRIVE_CLIENT_ID still wins when it is set, and the consent URL
// carries the contract Google's installed-app flow needs - response_type=code,
// the drive.file scope and nothing wider, and the custom-scheme redirect the
// manifest's intent-filter answers.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QUrl>
#include <QUrlQuery>

#include "DriveUploadTransport.h"

#include <kvp/auth/secretstore.h>

namespace {

const char kRegisteredClientId[] =
    "947896979289-nj6bifp5iv3lv3bobrpq5ikm535g8ma0.apps.googleusercontent.com";
const char kRegisteredRedirect[] =
    "com.googleusercontent.apps.947896979289-nj6bifp5iv3lv3bobrpq5ikm535g8ma0:/oauth2redirect";

} // namespace

class TstDriveTransport : public QObject
{
    Q_OBJECT

private slots:
    void unsetEnvironmentConsentsAsTheRegisteredClient();
    void theEnvironmentStillWins();
    void consentUrlCarriesTheRegisteredContract();
    void consentUrlFollowsTheEnvironmentClient();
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

    qunsetenv("TP_GOOGLE_DRIVE_CLIENT_ID");
}

QTEST_MAIN(TstDriveTransport)
#include "tst_drive_transport.moc"
