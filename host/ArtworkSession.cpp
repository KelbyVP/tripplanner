#include "ArtworkSession.h"

#include "AssetChannel.h"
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

#include <QLatin1StringView>
#include <QStandardPaths>
#include <QString>

class ArtworkSession::Impl
{
public:
    QNetworkArtworkTransport transport;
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
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);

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

    ArtworkPipelineLog::instance().setPath(ArtworkPipelineLog::defaultPath());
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
    AssetChannel *const all[] = {&m_impl->channel, &m_impl->captions, &m_impl->identity,
                                 &m_impl->occasions, &m_impl->group, &m_impl->packing,
                                 &m_impl->memories};
    for (AssetChannel *candidate : all) {
        if (candidate->descriptor().name == descriptor.name)
            return candidate;
    }
    return nullptr;
}

ITripRepository *ArtworkSession::tripRepository()
{
    return &m_impl->repository;
}
