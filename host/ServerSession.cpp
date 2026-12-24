#include "ServerSession.h"

#include "AppConfig.h"
#include "AssetChannel.h"
#include "ChannelIdentityPolicy.h"
#include "SyncWiring.h"
#include "conflict/ContestedSheetModel.h"
#include "AssetLoginPool.h"
#include "ArtworkPipelineLog.h"
#include "CatalogRemote.h"
#include "DayEventStore.h"
#include "ExpenseStore.h"
#include "PackItemStore.h"
#include "PlanViewModel.h"
#include "RecordId.h"
#include "TripGateViewModel.h"
#include "CheckinDescriptor.h"
#include "DayIdentityDescriptor.h"
#include "DayIdentityProject.h"
#include "DayTripRepository.h"
#include "FixtureRepository.h"
#include "MemoriesDescriptor.h"
#include "OnboardingService.h"
#include "OnboardingViewModel.h"
#include "OccasionDescriptor.h"
#include "PackingDescriptor.h"
#include "PushTokenChannel.h"
#include "QNetworkArtworkTransport.h"
#include "SyncPushChannel.h"
#include "SyncPullChannel.h"
#include "TravelItemStore.h"
#include "platform/IPlatformServices.h"
#include "store/DeviceStore.h"
#include "sync/SyncedCollections.h"
#include "sync/WriteQueue.h"

#include <QLatin1StringView>
#include <QPointer>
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
    std::optional<PushTokenChannel> pushTokens;
    CatalogRemote catalogRemote;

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

void ServerSession::setWillDestroyHook(void (*hook)(ServerSession *))
{
    g_willDestroy = hook;
}

ServerSession::ServerSession(QObject *parent)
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
    QObject::connect(&m_impl->catalogRemote, &CatalogRemote::availableScopesChanged,
                     this, &ServerSession::availableScopesChanged);
}

ServerSession::~ServerSession()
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

void ArtworkSession::flushSyncNow()
{
    if (m_impl && m_impl->push)
        m_impl->push->flush();
}

void ArtworkSession::configureFromEnvironment()
{
    const AppConfig config = AppConfig::fromEnvironment();
    const QString envUrl = !config.url.isEmpty() ? config.url : config.travelSyncUrl;
    OnboardingService *onboardingSvc = OnboardingService::instance();
    const QString onboardToken = onboardingSvc ? onboardingSvc->authToken() : QString();
    const QString onboardUser = onboardingSvc ? onboardingSvc->userId() : QString();
    const QString onboardDevice = onboardingSvc ? onboardingSvc->deviceId() : QString();
    const QString onboardHomeScope = onboardingSvc ? onboardingSvc->homeScopeId() : QString();
    QString url = envUrl;
    if (url.isEmpty() && onboardingSvc
        && (onboardingSvc->hasToken() || onboardingSvc->hasExplicitServerUrl())) {
        url = onboardingSvc->effectiveServerUrl(envUrl);
    }
    const QString scopeKey = !onboardUser.isEmpty() ? onboardUser : QStringLiteral("default");
    TripGateViewModel::defaultStore()->setScopeId(scopeKey);
    PlanViewModel::defaultSegmentStore()->setScopeId(scopeKey);
    DayEventStore::defaultStore()->setScopeId(scopeKey);
    ExpenseStore::defaultStore()->setScopeId(scopeKey);
    PackItemStore::defaultStore()->setScopeId(scopeKey);
    TravelItemStore::instance()->setScopeId(scopeKey);

    const QString gateTripId = TripGateViewModel::instance()->activeTripId();
    const QString effectiveTripId = !config.tripId.isEmpty()
        ? config.tripId
        : (isPbRecordId(gateTripId) ? gateTripId : QString());
    const QString email = config.artworkEmail.isEmpty()
        ? QStringLiteral("artwork-client@tripplanner.local")
        : config.artworkEmail;
    const QString password = config.artworkPassword;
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
        ChannelIdentityPolicy::applyShared(row.channel, url, email, password,
                                           appData + row.cacheSubdir);
        if (password.isEmpty() && !onboardToken.isEmpty() && !url.isEmpty()) {
            row.channel->setBaseUrl(url);
            row.channel->setCacheRoot(appData + row.cacheSubdir);
            row.channel->setBearerToken(onboardToken, onboardUser);
        }
    }

    // Brief 17 K4. Packing is a separate identity when env credentials are set;
    // otherwise adopt the onboarded user's persisted JWT.
    ChannelIdentityPolicy::applySeparate(&m_impl->packing, url, config.packingEmail,
                                         config.packingPassword,
                                         appData + QLatin1StringView("/packing/"));
    if (config.packingPassword.isEmpty() && !onboardToken.isEmpty() && !url.isEmpty()) {
        m_impl->packing.setBaseUrl(url);
        m_impl->packing.setCacheRoot(appData + QLatin1StringView("/packing/"));
        m_impl->packing.setBearerToken(onboardToken, onboardUser);
    }
    m_impl->packing.setTripId(effectiveTripId);

    ChannelIdentityPolicy::applySeparate(&m_impl->memories, url, config.memoriesEmail,
                                         config.memoriesPassword,
                                         appData + QLatin1StringView("/memories/"));
    if (config.memoriesPassword.isEmpty() && !onboardToken.isEmpty() && !url.isEmpty()) {
        m_impl->memories.setBaseUrl(url);
        m_impl->memories.setCacheRoot(appData + QLatin1StringView("/memories/"));
        m_impl->memories.setBearerToken(onboardToken, onboardUser);
    }

    // K17: the trip pick and the voyage date are env only. No production URL,
    // trip id, or reservation is compiled in, and K8 forbids the device clock.
    m_impl->identity.setTripId(effectiveTripId);
    m_impl->identity.setReservation(config.reservation);
    m_impl->identity.setLiveDateOverride(DayIdentityProject::parsePbDate(config.liveDate));
    // Trip item creates copy scope off this channel, the calendar the session
    // already loaded. The store does not open a second one.
    TravelItemStore::followIdentity(&m_impl->identity);
    QPointer<CatalogRemote> scopeSource(&m_impl->catalogRemote);
    TravelItemStore::instance()->setTripScopeResolver([scopeSource](const QString &tripId) {
        return scopeSource ? scopeSource->tripScopeFor(tripId) : QString();
    });
    if (!gateTripId.isEmpty())
        TravelItemStore::instance()->setActiveTripId(gateTripId);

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
    const QString effectiveDeviceId = !onboardDevice.isEmpty()
        ? onboardDevice
        : platformServices()->deviceId();
    TravelItemStore::instance()->configureEndpoint(url, onboardDevice);
    m_impl->writeStore.emplace(appData + QLatin1StringView("/sync/"),
                               DeviceStore::Backend::Sqlite);
    m_impl->writes.emplace(m_impl->writeStore->records(), m_impl->registry,
                           effectiveDeviceId, onboardUser);
    auto resolveSyncBearer = [this]() {
        if (!m_impl->packing.token().isEmpty())
            return m_impl->packing.token();
        if (OnboardingService *svc = OnboardingService::instance()) {
            const QString jwt = svc->authToken();
            if (!jwt.isEmpty())
                return jwt;
        }
        return m_impl->channel.token();
    };
    m_impl->push.emplace(m_impl->transport, resolveSyncBearer);
    m_impl->pull.emplace(m_impl->transport, resolveSyncBearer, &m_impl->packing);
    SyncWiring::bind(m_impl->transport, m_impl->packing, *m_impl->writeStore, *m_impl->writes,
                     *m_impl->push, *m_impl->pull, m_impl->repository, url);

    m_impl->pushTokens.emplace(m_impl->transport, resolveSyncBearer);
    m_impl->pushTokens->setBaseUrl(url);
    m_impl->pushTokens->setDeviceId(onboardDevice);
    m_impl->pushTokens->setScopeId(onboardHomeScope);
    m_impl->pushTokens->setWriteQueue(&(*m_impl->writes), &(*m_impl->push));
    if (!url.isEmpty() && !onboardToken.isEmpty() && !onboardDevice.isEmpty())
        m_impl->pushTokens->registerFromEnvironment();

    // The push channel lives here. A proposal queued by the sheet flushes it.
    // configureFromEnvironment can run again and replace the channel, so the
    // previous connection is dropped before the new one captures this object.
    if (ContestedSheetModel *sheet = ContestedSheetModel::installed()) {
        QObject::disconnect(sheet, &ContestedSheetModel::proposalQueued, this, nullptr);
        SyncPushChannel *m_push = &(*m_impl->push);
        QObject::connect(sheet, &ContestedSheetModel::proposalQueued, this,
                         [m_push](const QString &) { m_push->flush(); });
    }

    m_impl->catalogRemote.setTransport(&m_impl->transport);
    m_impl->catalogRemote.setLoginPool(&m_impl->logins);
    m_impl->catalogRemote.setBaseUrl(url);
    m_impl->catalogRemote.setIdentity(email, password);
    m_impl->catalogRemote.setBearerFallback(resolveSyncBearer);
    m_impl->catalogRemote.setPersonalScopeHint([onboardHomeScope]() {
        if (OnboardingService *svc = OnboardingService::instance()) {
            const QString live = svc->homeScopeId();
            if (!live.isEmpty())
                return live;
        }
        return onboardHomeScope;
    });
    m_impl->catalogRemote.bindStores(TripGateViewModel::defaultStore(),
                                     PlanViewModel::defaultSegmentStore(),
                                     DayEventStore::defaultStore(),
                                     ExpenseStore::defaultStore());
    if (!url.isEmpty()
        && (!onboardToken.isEmpty()
            || (!password.isEmpty() && config.tripId.isEmpty() && config.reservation.isEmpty()))) {
        m_impl->catalogRemote.refresh();
    }

    if (TripGateViewModel *gate = TripGateViewModel::instance()) {
        QObject::disconnect(gate, &TripGateViewModel::tripActivated, this, nullptr);
        const QString envTrip = config.tripId;
        QObject::connect(gate, &TripGateViewModel::tripActivated, this,
                         [this, envTrip](const QString &activatedId) {
                             const QString nextId = !envTrip.isEmpty()
                                 ? envTrip
                                 : (isPbRecordId(activatedId) ? activatedId : QString());
                             m_impl->identity.clearIdentitySnapshot();
                             m_impl->identity.setTripId(nextId);
                             m_impl->packing.setTripId(nextId);
                             m_impl->identity.refresh();
                             m_impl->repository.refresh();
                             TravelItemStore::instance()->setActiveTripId(activatedId);
                             TravelItemStore::instance()->refreshRemote();
                             if (m_impl->pull)
                                 m_impl->pull->pull();
                         });
    }

    if (OnboardingViewModel *onboardingVm = OnboardingViewModel::instance()) {
        QObject::disconnect(onboardingVm, &OnboardingViewModel::registrationSucceeded, this, nullptr);
        QObject::connect(onboardingVm, &OnboardingViewModel::registrationSucceeded, this,
                         [this]() { configureFromEnvironment(); });
    }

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

QVariantList ArtworkSession::availableWriteScopes() const
{
    return m_impl->catalogRemote.availableScopes();
}

void ArtworkSession::setActiveWriteScope(const QString &scopeId)
{
    m_impl->catalogRemote.setActiveWriteScope(scopeId);
}
