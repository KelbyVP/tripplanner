#include "ArtworkSession.h"

#include "AssetChannel.h"
#include "AssetLoginPool.h"
#include "ArtworkPipelineLog.h"
#include "CheckinDescriptor.h"
#include "DayIdentityDescriptor.h"
#include "DayIdentityProject.h"
#include "DayTripRepository.h"
#include "FixtureRepository.h"
#include "MemoriesDescriptor.h"
#include "OccasionDescriptor.h"
#include "PackingDescriptor.h"
#include "QNetworkArtworkTransport.h"
#include "SyncPushChannel.h"
#include "SyncPullChannel.h"
#include "TravelItemStore.h"
#include "platform/IPlatformServices.h"
#include "store/DeviceStore.h"
#include "sync/SyncedCollections.h"
#include "sync/WriteQueue.h"

#include <QLatin1StringView>
#include "AppPaths.h"
#include <QString>

#include <array>
#include <optional>

class ArtworkSession::Impl
{
public:
    QNetworkArtworkTransport transport;
    /// Defect D-16. One login per identity for the whole session, rather
    /// than one per channel: five of the seven below carry the same
    /// credentials, and a cold start signed that traveler in five times.
    /// Declared before the channels, so it outlives the pointers they hold.
    AssetLoginPool logins;
    ArtworkPipelineLog pipelineLog;
    AssetChannel channel{transport, kArtworkDescriptor};
    AssetChannel captions{transport, kCaptionDescriptor};
    AssetChannel identity{transport, kDayIdentityDescriptor};
    AssetChannel occasions{transport, kOccasionDescriptor};
    // Brief 14 K15. A fifth descriptor on the same class and the same transport.
    AssetChannel group{transport, kCheckinDescriptor};
    AssetChannel packing{transport, kPackingDescriptor};
    AssetChannel memories{transport, kMemoriesDescriptor};
    DayTripRepository repository{FixtureRepository::instance(), &identity, &occasions,
                                 &group, &packing};

    // I-2 / TDD step 3.6. This device's write queue and the thing that carries
    // what is in it. Built in configureFromEnvironment rather than here,
    // because all three need a path and a URL that only the environment knows,
    // and an empty root would have the store write beside the working
    // directory. Held by value in order: the store outlives the queue that
    // holds its records by reference, and the queue outlives the push channel.
    kvp::sync::CollectionRegistry registry{SyncedCollections::shipped()};
    std::optional<DeviceStore> writeStore;
    std::optional<WriteQueue> writes;
    std::optional<SyncPushChannel> push;
    std::optional<SyncPullChannel> pull;

    /// Every channel this session owns. Defect D-16 wires them onto `logins`
    /// through this list, and `ArtworkSession::channel(descriptor)` resolves
    /// through it too: an eighth descriptor added to one and not the other
    /// would sign its traveler in twice, silently.
    std::array<AssetChannel *, 7> everyChannel()
    {
        return {&channel, &captions, &identity, &occasions, &group, &packing, &memories};
    }
};

namespace {

/// Every channel this session runs, with the app-data subdirectory its store
/// uses. A new asset type is one more row; it is never a fourth copy of the
/// login and cache-root block below.
struct WiredChannel {
    AssetChannel *channel;
    QLatin1StringView cacheSubdir;
};

void (*g_willDestroy)(ArtworkSession *) = nullptr;

} // namespace

void ArtworkSession::setWillDestroyHook(void (*hook)(ArtworkSession *))
{
    g_willDestroy = hook;
}

ArtworkSession::ArtworkSession(QObject *parent)
    : QObject(parent)
    , m_impl(new Impl)
{
    // Before anything is configured, because a channel that logs in is not
    // always one this session configured: the descriptor tests drive a channel
    // straight off `channel(descriptor)`.
    for (AssetChannel *channel : m_impl->everyChannel()) {
        channel->setLoginPool(&m_impl->logins);
        channel->setPipelineLog(&m_impl->pipelineLog);
    }
}

ArtworkSession::~ArtworkSession()
{
    // Brief 14 K26. The repository lives in m_impl, so any Leave-by reading it
    // has to be moved off before the delete below. A QObject::destroyed
    // connection cannot do this: that signal fires from ~QObject, after this
    // body has run, and hands Leave-by a freed repository. App wiring owns
    // that repoint (SessionAttach.cpp) and registers it here.
    if (g_willDestroy)
        g_willDestroy(this);
    TravelItemStore::unfollowIdentity(&m_impl->identity);
    delete m_impl;
}

void ArtworkSession::configureFromEnvironment()
{
    const QString url = qEnvironmentVariable("TP_URL").trimmed();
    const QString envEmail = qEnvironmentVariable("TP_ARTWORK_EMAIL").trimmed();
    const QString email = envEmail.isEmpty()
        ? QStringLiteral("artwork-client@tripplanner.local")
        : envEmail;
    const QString password = qEnvironmentVariable("TP_ARTWORK_PASSWORD");
    const QString appData =
        AppPaths::appData();

    // K16: the same smallest editor login for every channel. Each one still
    // auths itself; only the credentials are shared.
    const WiredChannel wired[] = {
        {&m_impl->channel, QLatin1StringView("/artwork/")},
        {&m_impl->captions, QLatin1StringView("/captions/")},
        {&m_impl->identity, QLatin1StringView("/days/")},
        // Brief 11 K16: a new root, and a file that shares only its name with
        // the caption store. Different shape, different owner.
        {&m_impl->occasions, QLatin1StringView("/occasions/")},
        // Brief 14 K23: group/<userId>.json, and the one pending create beside
        // it. No TP_GROUP_EMAIL - the same login rides every channel, and the
        // K16 actor gate is what decides whether this one may share.
        {&m_impl->group, QLatin1StringView("/group/")},
    };
    for (const WiredChannel &row : wired) {
        row.channel->setBaseUrl(url);
        row.channel->setEmail(email);
        row.channel->setPassword(password);
        row.channel->setCacheRoot(appData + row.cacheSubdir);
    }

    // Brief 17 K4. Packing is a separate identity. Never copy TP_ARTWORK_EMAIL,
    // and artwork-client is a hard deny that leaves packing idle with no disk.
    const QString packingEmail = qEnvironmentVariable("TP_PACKING_EMAIL").trimmed();
    const QString packingPassword = qEnvironmentVariable("TP_PACKING_PASSWORD");
    m_impl->packing.setBaseUrl(url);
    m_impl->packing.setCacheRoot(appData + QLatin1StringView("/packing/"));
    const bool packingDenied = packingEmail.isEmpty()
        || packingEmail.compare(QLatin1String("artwork-client@tripplanner.local"),
                                Qt::CaseInsensitive)
            == 0;
    if (!packingDenied) {
        m_impl->packing.setEmail(packingEmail);
        m_impl->packing.setPassword(packingPassword);
    }
    m_impl->packing.setTripId(qEnvironmentVariable("TP_TRIP_ID").trimmed());

    const QString memoriesEmail = qEnvironmentVariable("TP_MEMORIES_EMAIL").trimmed();
    const QString memoriesPassword = qEnvironmentVariable("TP_MEMORIES_PASSWORD");
    m_impl->memories.setBaseUrl(url);
    m_impl->memories.setCacheRoot(appData + QLatin1StringView("/memories/"));
    const bool memoriesDenied = memoriesEmail.isEmpty()
        || memoriesEmail.compare(QLatin1String("artwork-client@tripplanner.local"),
                                   Qt::CaseInsensitive)
            == 0;
    if (!memoriesDenied) {
        m_impl->memories.setEmail(memoriesEmail);
        m_impl->memories.setPassword(memoriesPassword);
    }

    // K17: the trip pick and the voyage date are env only. No production URL,
    // trip id, or reservation is compiled in, and K8 forbids the device clock.
    m_impl->identity.setTripId(qEnvironmentVariable("TP_TRIP_ID").trimmed());
    m_impl->identity.setReservation(
        qEnvironmentVariable("TP_TRIP_RESERVATION").trimmed());
    m_impl->identity.setLiveDateOverride(DayIdentityProject::parsePbDate(
        qEnvironmentVariable("TP_LIVE_DATE").trimmed()));
    // Trip item creates copy scope off this channel, the calendar the session
    // already loaded. The store does not open a second one.
    TravelItemStore::followIdentity(&m_impl->identity);

    // I-2. The write side of the repository, wired here because this is the one
    // place that knows the server, the device and the disk. Without it every
    // Pack tap was refused by `canEditChecklist()` and the screen shipped
    // read-only - the write half of Brief 17 existed and reached nothing.
    //
    // The device id is `platformServices()`, never a second minting: K21 says
    // one device has one id, and the server tells two devices' pushes apart by
    // it. The bearer is asked for at send time and is the PACKING channel's
    // token, because packing is its own identity (Brief 17 K4) and a copy taken
    // here would be the stale one by the first flush.
    m_impl->writeStore.emplace(appData + QLatin1StringView("/sync/"));
    m_impl->writes.emplace(m_impl->writeStore->records(), m_impl->registry,
                           platformServices()->deviceId());
    m_impl->push.emplace(m_impl->transport,
                         [this] { return m_impl->packing.token(); });
    m_impl->push->setBaseUrl(url);
    m_impl->push->setQueue(&*m_impl->writes);
    m_impl->repository.setWriteQueue(&*m_impl->writes);
    m_impl->repository.setWritePush(&*m_impl->push);
    m_impl->pull.emplace(m_impl->transport,
                         [this] { return m_impl->packing.token(); },
                         &m_impl->packing);
    m_impl->pull->setBaseUrl(url);
    m_impl->repository.setWritePull(&*m_impl->pull);
    m_impl->pull->pull();

    m_impl->pipelineLog.setPath(ArtworkPipelineLog::defaultPath());
}

IPipelineLog *ArtworkSession::pipelineLog()
{
    return &m_impl->pipelineLog;
}

AssetChannel *ArtworkSession::channel()
{
    return &m_impl->channel;
}

AssetChannel *ArtworkSession::captionChannel()
{
    return &m_impl->captions;
}

AssetChannel *ArtworkSession::channel(const AssetDescriptor &descriptor)
{
    for (AssetChannel *candidate : m_impl->everyChannel()) {
        if (candidate->descriptor().name == descriptor.name)
            return candidate;
    }
    return nullptr;
}

ITripRepository *ArtworkSession::tripRepository()
{
    return &m_impl->repository;
}
