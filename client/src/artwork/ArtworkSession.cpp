#include "ArtworkSession.h"

#include "AssetChannel.h"
#include "ArtworkPipelineLog.h"
#include "DayIdentityCache.h"
#include "DayTripRepository.h"
#include "FixtureRepository.h"
#include "OccasionCache.h"
#include "QNetworkArtworkTransport.h"

#include <QStandardPaths>
#include <QString>

class ArtworkSession::Impl
{
public:
    QNetworkArtworkTransport transport;
    DayIdentityCache cache{
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/days/")};
    OccasionCache occasionCache{
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/occasions/")};
    TripRepositorySignals tripSignals;
    DayTripRepository trips{transport,
                            FixtureRepository::instance(),
                            &tripSignals,
                            &cache,
                            &occasionCache};
    AssetChannel channel{transport, artworkDescriptor()};
    AssetChannel captions{transport, captionDescriptor()};
};

ArtworkSession::ArtworkSession(QObject *parent)
    : QObject(parent)
    , m_impl(new Impl)
{
}

ArtworkSession::~ArtworkSession()
{
    delete m_impl;
}

void ArtworkSession::configureFromEnvironment()
{
    AssetChannel *ch = channel();
    const QString url = qEnvironmentVariable("TP_URL").trimmed();
    const QString email = qEnvironmentVariable("TP_ARTWORK_EMAIL").trimmed();
    const QString identity = email.isEmpty()
                                 ? QStringLiteral("artwork-client@tripplanner.local")
                                 : email;
    const QString password = qEnvironmentVariable("TP_ARTWORK_PASSWORD");
    ch->setBaseUrl(url);
    ch->setEmail(identity);
    ch->setPassword(password);
    const QString root =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/artwork/");
    ch->setCacheRoot(root);
    AssetChannel *caps = captionChannel();
    caps->setBaseUrl(url);
    caps->setEmail(identity);
    caps->setPassword(password);
    const QString capRoot =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/captions/");
    caps->setCacheRoot(capRoot);
    m_impl->trips.setBaseUrl(url);
    m_impl->trips.setEmail(identity);
    m_impl->trips.setPassword(password);
    m_impl->trips.setTripId(qEnvironmentVariable("TP_TRIP_ID").trimmed());
    m_impl->trips.setReservation(qEnvironmentVariable("TP_TRIP_RESERVATION").trimmed());
    m_impl->trips.setLiveDateOverride(qEnvironmentVariable("TP_LIVE_DATE").trimmed());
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

ITripRepository *ArtworkSession::tripRepository()
{
    return &m_impl->trips;
}

TripRepositorySignals *ArtworkSession::tripRepositorySignals()
{
    return &m_impl->tripSignals;
}
