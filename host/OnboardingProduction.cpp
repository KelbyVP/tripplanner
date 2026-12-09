#include "AppConfig.h"
#include "QmlSingleton.h"
#include "DeviceRegisterChannel.h"
#include "OnboardingService.h"
#include "OnboardingViewModel.h"
#include "QNetworkArtworkTransport.h"

#include <QQmlEngine>

namespace {

struct ProductionStack
{
    QNetworkArtworkTransport transport;
    DeviceRegisterChannel channel;
    OnboardingService service;
    OnboardingViewModel viewModel;

    ProductionStack()
        : channel(transport)
        , service(channel)
        , viewModel(service)
    {
        QQmlEngine::setObjectOwnership(&viewModel, QQmlEngine::CppOwnership);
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

} // namespace

OnboardingService *OnboardingService::instance()
{
    ProductionStack *live = stack();
    const AppConfig cfg = AppConfig::fromEnvironment();
    live->channel.setBaseUrl(!cfg.url.isEmpty() ? cfg.url : cfg.travelSyncUrl);
    return &live->service;
}

OnboardingViewModel *OnboardingViewModel::instance()
{
    ProductionStack *live = stack();
    const AppConfig cfg = AppConfig::fromEnvironment();
    live->channel.setBaseUrl(!cfg.url.isEmpty() ? cfg.url : cfg.travelSyncUrl);
    return &live->viewModel;
}

OnboardingViewModel *OnboardingViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<OnboardingViewModel>(engine, [] { return OnboardingViewModel::instance(); });
}
