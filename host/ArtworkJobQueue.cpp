#include "ArtworkJobQueue.h"

void ArtworkJobQueue::bind(AssetJob::Kind kind, Handler handler)
{
    m_handlers.insert(static_cast<int>(kind), std::move(handler));
}

void ArtworkJobQueue::start(const AssetJob &job) const
{
    const Handler handler = m_handlers.value(static_cast<int>(job.kind));
    if (handler)
        handler(job);
}
