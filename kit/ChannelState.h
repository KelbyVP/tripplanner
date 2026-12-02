#pragma once

#include "SyncChip.h"

#include <QString>

/// The one parse of a channel word. `idle`, `checking`, `ready`, `offline`,
/// and `failed` are the words the repository already speaks. Anything else,
/// including the diary's `empty`, is Idle. The diary chip still treats only
/// Offline and Failed as faults; that collapse stays in SyncChip.
namespace ChannelState {

SyncState fromString(const QString &name);
QString toString(SyncState state);

enum SyncFault { NoSyncFault, OfflineSyncFault, FailedSyncFault };

/// The fault the sync strip is reporting, taken from the same two inputs
/// SyncChip::compose uses, so a screen does not have to read the glyph.
SyncFault faultFor(SyncState day, const QString &occasionState);

} // namespace ChannelState
