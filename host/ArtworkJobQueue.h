#pragma once

#include "AssetDescriptor.h"

#include <QHash>
#include <functional>

/// Dispatch table for one asset channel's jobs. The channel registers a
/// handler per kind; startJob no longer switches.
class ArtworkJobQueue
{
public:
    using Handler = std::function<void(const AssetJob &)>;

    void bind(AssetJob::Kind kind, Handler handler);
    void start(const AssetJob &job) const;

private:
    QHash<int, Handler> m_handlers;
};
