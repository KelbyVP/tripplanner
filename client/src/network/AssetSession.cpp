#include "AssetSession.h"

#include "AssetChannel.h"
#include "ArtworkPipelineLog.h"

#include <QStandardPaths>
#include <QString>

class AssetSession::Impl
{
public:
    explicit Impl(IAssetTransport &transport)
        : channel(transport)
    {
    }

    AssetChannel channel;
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
    ch->setBaseUrl(qEnvironmentVariable("TP_URL").trimmed());
    const QString email = qEnvironmentVariable("TP_ARTWORK_EMAIL").trimmed();
    ch->setEmail(email.isEmpty()
                     ? QStringLiteral("artwork-client@tripplanner.local")
                     : email);
    ch->setPassword(qEnvironmentVariable("TP_ARTWORK_PASSWORD"));
    const QString root =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/artwork/");
    ch->setCacheRoot(root);
    const QString capRoot =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/captions/");
    ch->setCaptionCacheRoot(capRoot);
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
