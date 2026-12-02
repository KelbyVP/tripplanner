#pragma once

#include <QString>

class AssetChannel;
class DayTripRepository;
class DeviceStore;
class IAssetTransport;
class SyncPullChannel;
class SyncPushChannel;
class WriteQueue;

/// Binds the device write queue to the packing channel's token. The
/// bearer is read at send time so a copy taken at startup cannot go stale.
class SyncWiring
{
public:
    static void bind(IAssetTransport &transport, AssetChannel &packing,
                     DeviceStore &store, WriteQueue &writes, SyncPushChannel &push,
                     SyncPullChannel &pull, DayTripRepository &repository,
                     const QString &url);
};
