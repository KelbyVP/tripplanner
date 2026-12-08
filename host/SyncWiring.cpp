#include "SyncWiring.h"

#include "AssetChannel.h"
#include "DayTripRepository.h"
#include "SyncPullChannel.h"
#include "SyncPushChannel.h"
#include "conflict/ContestedSheetModel.h"
#include "store/DeviceStore.h"
#include "sync/WriteQueue.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QPointer>

namespace {

QJsonArray pulledLines(SyncPullChannel *pull)
{
    QJsonArray collections;
    const QStringList names = pull->pulledCollections();
    for (const QString &name : names) {
        QJsonObject line;
        line.insert(QStringLiteral("collection"), name);
        line.insert(QStringLiteral("rows"), pull->pulledRows(name));
        const QJsonArray deleted = pull->pulledDeleted(name);
        if (!deleted.isEmpty())
            line.insert(QStringLiteral("deleted"), deleted);
        collections.append(line);
    }
    return collections;
}

} // namespace

void SyncWiring::bind(IAssetTransport &transport, AssetChannel &packing, DeviceStore &store,
                      WriteQueue &writes, SyncPushChannel &push, SyncPullChannel &pull,
                      DayTripRepository &repository, const QString &url)
{
    Q_UNUSED(store);
    const QString devId = writes.deviceId();
    if (!devId.isEmpty()) {
        transport.setDeviceId(devId);
        push.setDeviceId(devId);
        pull.setDeviceId(devId);
    }
    push.setBaseUrl(url);
    push.setQueue(&writes);
    repository.setWriteQueue(&writes);
    repository.setWritePush(&push);
    pull.setBaseUrl(url);
    repository.setWritePull(&pull);

    ContestedSheetModel *sheet = ContestedSheetModel::installed();
    if (sheet)
        sheet->setWriteQueue(&writes);
    QPointer<ContestedSheetModel> boundSheet(sheet);

    SyncPullChannel *pullPtr = &pull;
    WriteQueue *writesPtr = &writes;
    AssetChannel *packingPtr = &packing;
    DayTripRepository *repoPtr = &repository;
    pullPtr->setPulledHook([pullPtr, writesPtr, packingPtr, repoPtr, boundSheet]() {
        const QJsonArray lines = pulledLines(pullPtr);
        writesPtr->applyPull(lines);
        const QJsonArray pulledPacking = pullPtr->pulledRows(QStringLiteral("packing_plans"));
        if (!pulledPacking.isEmpty())
            packingPtr->applyPulledPackingPlans(pulledPacking);
        ContestedSheetModel *targetSheet = boundSheet ? boundSheet.data()
                                                      : ContestedSheetModel::installed();
        if (targetSheet)
            targetSheet->takePull(lines);
        emit repoPtr->notifier().changed();
    });

    push.setSettledHook([pullPtr, repoPtr](const QString &) {
        emit repoPtr->notifier().changed();
        pullPtr->pull();
    });

    pull.pull();
}
