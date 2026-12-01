#pragma once

#include "core/RepoTypes.h"

class IInTownFeed
{
public:
    virtual ~IInTownFeed() = default;

    /// Brief 20 K47. InTown windows returned from host GET / last-good.
    virtual QJsonArray inTownWindows() const { return {}; }
};
