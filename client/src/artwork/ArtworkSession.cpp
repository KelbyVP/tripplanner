#include "ArtworkSession.h"

#include "ArtworkChannel.h"
#include "ArtworkPipelineLog.h"
#include "QNetworkArtworkTransport.h"

#include <QStandardPaths>
#include <QString>

class ArtworkSession::Impl
{
public:
    QNetworkArtworkTransport transport;
    ArtworkChannel channel{transport};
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
    ArtworkChannel *ch = channel();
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
    ArtworkPipelineLog::instance().setPath(ArtworkPipelineLog::defaultPath());
}

ArtworkChannel *ArtworkSession::channel()
{
    return &m_impl->channel;
}
