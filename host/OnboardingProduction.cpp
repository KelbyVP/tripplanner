#include "DeviceRegisterChannel.h"
#include "OnboardingService.h"
#include "OnboardingViewModel.h"
#include "QNetworkArtworkTransport.h"

#include <QtEnvironmentVariables>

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

OnboardingViewModel *OnboardingViewModel::instance()
{
    ProductionStack *live = stack();
    live->channel.setBaseUrl(qEnvironmentVariable("TP_URL").trimmed());
    return &live->viewModel;
}

OnboardingViewModel *OnboardingViewModel::create(QQmlEngine *, QJSEngine *)
{
    return instance();
}
