#include "ChannelState.h"

#include <QLatin1String>

namespace ChannelState {

SyncState fromString(const QString &name)
{
    if (name == QLatin1String("checking"))
        return SyncState::Checking;
    if (name == QLatin1String("ready"))
        return SyncState::Ready;
    if (name == QLatin1String("offline"))
        return SyncState::Offline;
    if (name == QLatin1String("failed"))
        return SyncState::Failed;
    return SyncState::Idle;
}

QString toString(SyncState state)
{
    switch (state) {
    case SyncState::Checking:
        return QStringLiteral("checking");
    case SyncState::Ready:
        return QStringLiteral("ready");
    case SyncState::Offline:
        return QStringLiteral("offline");
    case SyncState::Failed:
        return QStringLiteral("failed");
    case SyncState::Idle:
        break;
    }
    return QStringLiteral("idle");
}

SyncFault faultFor(SyncState day, const QString &occasionState)
{
    SyncState reported = day;
    if (reported != SyncState::Offline && reported != SyncState::Failed) {
        const SyncState diary = fromString(occasionState);
        if (diary == SyncState::Offline || diary == SyncState::Failed)
            reported = diary;
    }
    if (reported == SyncState::Failed)
        return FailedSyncFault;
    if (reported == SyncState::Offline)
        return OfflineSyncFault;
    return NoSyncFault;
}

} // namespace ChannelState
