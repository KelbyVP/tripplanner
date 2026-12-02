#include "AssetChannel.h"
#include "AssetChannelDetail.h"

#include "ArtworkCacheWriter.h"
#include "AssetAuthenticator.h"
#include "IPipelineLog.h"
#include "ReplyJson.h"

#include "AssetLoginPool.h"

#include <memory>

#include "ArtworkCache.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>
#include <QUrl>
#include <QUrlQuery>

using namespace tpchannel;

AssetChannel::AssetChannel(IAssetTransport &transport, const AssetDescriptor &descriptor)
    : m_transport(transport)
    , m_router(transport)
    , m_descriptor(descriptor)
    , m_packState(QStringLiteral("idle"))
    , m_ensure({})
{
    if (m_descriptor.refreshMs > 0)
        m_pollIntervalMs = m_descriptor.refreshMs;
    m_jobs.bind(AssetJob::Kind::Primary, [this](const AssetJob &job) {
        if (m_descriptor.binaryPayload)
            m_artwork.startHero(job);
        else
            m_captions.startCaption(job);
    });
    m_jobs.bind(AssetJob::Kind::Prefetch, [this](const AssetJob &job) { m_artwork.startPrefetchHero(job); });
    m_jobs.bind(AssetJob::Kind::Occasion, [this](const AssetJob &job) { m_artwork.startOccasion(job); });
    m_jobs.bind(AssetJob::Kind::PrefetchOccasionList,
                [this](const AssetJob &job) { m_artwork.startPrefetchOccasionList(job); });
    m_jobs.bind(AssetJob::Kind::RetryPending, [this](const AssetJob &) { m_artwork.startRetryPending(); });
    m_artwork.bindHeroHost();
}

#include "moc_AssetChannel.cpp"
