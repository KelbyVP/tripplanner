#include "AssetSession.h"

#include "AssetChannel.h"
#include "ArtworkPipelineLog.h"
#include "DayTripRepository.h"
#include "FixtureRepository.h"
#include "ITripRepository.h"

#include <QDate>
#include <QStandardPaths>
#include <QString>

class AssetSession::Impl
{
public:
    explicit Impl(IAssetTransport &transport)
        : channel(transport)
        , repository(FixtureRepository::instance(), &channel, QString())
    {
    }

    AssetChannel channel;
    DayTripRepository repository;
};

AssetSession::AssetSession(IAssetTransport &transport, QObject *parent)
    : QObject(parent)
    , m_impl(new Impl(transport))
{
}

AssetSession::~AssetSession()
{
    delete m_impl;
}

void AssetSession::configureFromEnvironment()
{
    AssetChannel *ch = channel();
    DayTripRepository *repo = &m_impl->repository;
    const QString email = qEnvironmentVariable("TP_ARTWORK_EMAIL").trimmed();
    const QString resolvedEmail = email.isEmpty()
        ? QStringLiteral("artwork-client@tripplanner.local")
        : email;
    ch->setEmail(resolvedEmail);
    repo->setEmail(resolvedEmail);

    const QString appData =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    ch->setCacheRoot(appData + QStringLiteral("/artwork/"));
    ch->setCaptionCacheRoot(appData + QStringLiteral("/captions/"));
    repo->setCacheRoot(appData + QStringLiteral("/days/"));

    repo->setTripId(qEnvironmentVariable("TP_TRIP_ID").trimmed());
    repo->setReservation(qEnvironmentVariable("TP_TRIP_RESERVATION").trimmed());
    repo->setLiveDateOverride(QDate::fromString(
        qEnvironmentVariable("TP_LIVE_DATE").trimmed(), Qt::ISODate));

    repo->setBaseUrl(qEnvironmentVariable("TP_URL").trimmed());
    repo->setPassword(qEnvironmentVariable("TP_ARTWORK_PASSWORD"));
    ArtworkPipelineLog::instance().setPath(ArtworkPipelineLog::defaultPath());
}

AssetChannel *AssetSession::channel()
{
    return &m_impl->channel;
}

AssetChannel *AssetSession::captionChannel()
{
    return &m_impl->channel;
}

ITripRepository *AssetSession::tripRepository()
{
    return &m_impl->repository;
}
