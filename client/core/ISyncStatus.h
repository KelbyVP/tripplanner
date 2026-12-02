#pragma once

#include "core/RepoTypes.h"
#include "SyncChip.h"

class ISyncStatus
{
public:
    virtual ~ISyncStatus() = default;

    virtual SyncState state() const = 0;
    virtual QDateTime asOf() const = 0;
    virtual RepoError lastError() const = 0;
};
