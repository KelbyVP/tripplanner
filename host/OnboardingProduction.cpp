#include "AppConfig.h"
#include "AppPaths.h"
#include "DeviceRegisterChannel.h"
#include "DriveConsentSignIn.h"
#include "DriveUploadTransport.h"
#include "OnboardingService.h"
#include "OnboardingViewModel.h"
#include "QNetworkArtworkTransport.h"
#include "QmlSingleton.h"
#include "backup/DriveBackupController.h"
#include "store/FileKeyValueStore.h"

#include <QDir>
#include <QQmlEngine>

namespace {

struct ProductionStack
{
    QNetworkArtworkTransport transport;
    DeviceRegisterChannel channel;
    OnboardingService service;
    OnboardingViewModel viewModel;
    FileKeyValueStore *driveFileSecrets{nullptr};
    kvp::auth::KeyValueSecretStore *driveSecrets{nullptr};
    DriveUploadTransport *driveTransport{nullptr};
    DriveConsentSignIn *driveSignIn{nullptr};
    DriveBackupController *driveBackup{nullptr};

    void ensureDriveBackup()
    {
        if (driveBackup)
            return;
        const QString capturesRoot = QDir(AppPaths::appData()).filePath(QStringLiteral("captures"));
        QDir().mkpath(capturesRoot);
        driveFileSecrets = new FileKeyValueStore(QDir(capturesRoot).filePath(QStringLiteral("secrets.json")));
        driveSecrets = new kvp::auth::KeyValueSecretStore(*driveFileSecrets);
        driveTransport = new DriveUploadTransport(*driveSecrets);
        driveSignIn = new DriveConsentSignIn(driveTransport);
        driveBackup = new DriveBackupController(nullptr, capturesRoot, *driveSecrets);
        driveBackup->setTransport(driveTransport);
    }

    ProductionStack()
        : channel(transport)
        , service(channel)
        , viewModel(service)
    {
        QQmlEngine::setObjectOwnership(&viewModel, QQmlEngine::CppOwnership);
        viewModel.setDriveBackupActions(
            [this](const QString &scopeId,
                   std::function<void(bool ok, const QString &message)> done) {
                ensureDriveBackup();
                driveSignIn->startSignIn(
                    scopeId,
                    [this, scopeId, done](const QString &accountId,
                                          const QString &folderId,
                                          bool ok) {
                        if (driveBackup)
                            driveBackup->completeConsent(scopeId, accountId, folderId, ok);
                        if (done) {
                            done(ok, ok ? QString()
                                        : QStringLiteral("Google Drive sign-in did not complete."));
                        }
                    });
            },
            [this](const QString &scopeId) {
                ensureDriveBackup();
                if (driveBackup)
                    driveBackup->decline(scopeId);
            });
    }
};

ProductionStack *stack()
{
    // The transport owns a QNetworkAccessManager. Destroying that after
    // QGuiApplication is gone is not safe, so this stack is never freed.
    static ProductionStack *live = nullptr;
    if (!live)
        live = new ProductionStack();
    return live;
}

void syncChannelEndpoint(ProductionStack *live)
{
    const AppConfig cfg = AppConfig::fromEnvironment();
    const QString envUrl = !cfg.url.isEmpty() ? cfg.url : cfg.travelSyncUrl;
    live->channel.setBaseUrl(live->service.effectiveServerUrl(envUrl));
}

} // namespace

OnboardingService *OnboardingService::instance()
{
    ProductionStack *live = stack();
    syncChannelEndpoint(live);
    return &live->service;
}

OnboardingViewModel *OnboardingViewModel::instance()
{
    ProductionStack *live = stack();
    syncChannelEndpoint(live);
    return &live->viewModel;
}

OnboardingViewModel *OnboardingViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<OnboardingViewModel>(engine, [] { return OnboardingViewModel::instance(); });
}
