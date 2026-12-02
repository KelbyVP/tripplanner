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

namespace {

QJsonArray pulledLines(SyncPullChannel *pull)
{
    QJsonArray collections;
    const QStringList names = pull->pulledCollections();
    for (const QString &name : names) {
        QJsonObject line;
        line.insert(QStringLiteral("collection"), name);
        line.insert(QStringLiteral("rows"), pull->pulledRows(name));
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
    push.setBaseUrl(url);
    push.setQueue(&writes);
    repository.setWriteQueue(&writes);
    repository.setWritePush(&push);
    pull.setBaseUrl(url);
    repository.setWritePull(&pull);

    // The sheet reads the same queue the push channel drains. The hook runs
    // after a landed answer is stored, so open conflicts and their rows are
    // already in pulledRows when the model asks.
    SyncPullChannel *m_pull = &pull;
    if (ContestedSheetModel *sheet = ContestedSheetModel::installed()) {
        sheet->setWriteQueue(&writes);
        m_pull->setPulledHook([m_pull, sheet] {
            sheet->takePull(pulledLines(m_pull));
        });
    }

    pull.pull();
    Q_UNUSED(transport);
    Q_UNUSED(packing);
}
