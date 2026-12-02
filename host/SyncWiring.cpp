#include "SyncWiring.h"

#include "AssetChannel.h"
#include "DayTripRepository.h"
#include "SyncPullChannel.h"
#include "SyncPushChannel.h"
#include "store/DeviceStore.h"
#include "sync/WriteQueue.h"

void SyncWiring::bind(IAssetTransport &transport, AssetChannel &packing, DeviceStore &store,
                      WriteQueue &writes, SyncPushChannel &push, SyncPullChannel &pull,
                      DayTripRepository &repository, const QString &url)
{
    Q_UNUSED(store);
    push.setBaseUrl(url);
    push.setQueue(&writes);
    repository.setWriteQueue(&writes);
    repository.setWritePush(&push);
    pull.setBaseUrl(url);
    repository.setWritePull(&pull);
    pull.pull();
    Q_UNUSED(transport);
    Q_UNUSED(packing);
}
