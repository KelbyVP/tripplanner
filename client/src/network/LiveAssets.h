#pragma once

#include "AssetSession.h"
#include "QNetworkAssetTransport.h"
#include "TodayViewModel.h"

/// Composition root payload. Lives with the Network target so main.cpp
/// never names a QNetwork type.
struct LiveAssets
{
    QNetworkAssetTransport transport;
    AssetSession session{transport};

    LiveAssets()
    {
        session.configureFromEnvironment();
        TodayViewModel::setSharedChannels(session.channel(), session.captionChannel());
        TodayViewModel::setSharedTripRepository(session.tripRepository());
    }
};
