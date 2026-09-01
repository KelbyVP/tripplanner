#include "AssetReplyRouter.h"

AssetReplyRouter::AssetReplyRouter(IAssetTransport &transport)
    : m_transport(transport)
{
    m_conn = QObject::connect(
        m_transport.transportSignals(),
        &AssetTransportSignals::finished,
        [this](const QString &requestId, const ArtworkReply &reply) {
            const std::function<void(ArtworkReply)> done = m_pending.take(requestId);
            if (done)
                done(reply);
        });
}

AssetReplyRouter::~AssetReplyRouter()
{
    QObject::disconnect(m_conn);
    m_pending.clear();
}

void AssetReplyRouter::remember(const QString &id, std::function<void(ArtworkReply)> done)
{
    if (!id.isEmpty() && done)
        m_pending.insert(id, std::move(done));
}

QString AssetReplyRouter::get(const QUrl &url, const QString &bearer,
                              std::function<void(ArtworkReply)> done)
{
    const QString id = m_transport.get(url, bearer);
    remember(id, std::move(done));
    return id;
}

QString AssetReplyRouter::post(const QUrl &url, const QString &bearer, const QByteArray &json,
                               std::function<void(ArtworkReply)> done)
{
    const QString id = m_transport.post(url, bearer, json);
    remember(id, std::move(done));
    return id;
}

QString AssetReplyRouter::patch(const QUrl &url, const QString &bearer, const QByteArray &json,
                                std::function<void(ArtworkReply)> done)
{
    const QString id = m_transport.patch(url, bearer, json);
    remember(id, std::move(done));
    return id;
}

void AssetReplyRouter::cancel(const QString &requestId)
{
    m_pending.remove(requestId);
}

void AssetReplyRouter::cancelAll()
{
    m_pending.clear();
}

int AssetReplyRouter::pendingCount() const
{
    return m_pending.size();
}

// AUTOMOC does not moc AssetTransportSignals from the header alone.
#include "moc_IAssetTransport.cpp"
