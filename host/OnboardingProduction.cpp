#include "OnboardingProduction.h"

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

ProductionStack &stack()
{
    static ProductionStack s;
    return s;
}

} // namespace

OnboardingViewModel *makeProductionOnboarding()
{
    return OnboardingViewModel::instance();
}

OnboardingViewModel *OnboardingViewModel::instance()
{
    ProductionStack &live = stack();
    live.channel.setBaseUrl(qEnvironmentVariable("TP_URL").trimmed());
    return &live.viewModel;
}

OnboardingViewModel *OnboardingViewModel::create(QQmlEngine *, QJSEngine *)
{
    return instance();
}
