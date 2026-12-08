#include "AssetReplyRouter.h"

AssetReplyRouter::AssetReplyRouter(IAssetTransport &transport)
    : m_transport(transport)
{
    m_conn = QObject::connect(
        m_transport.transportSignals(),
        &AssetTransportSignals::finished,
        [this](const QString &requestId, const ArtworkReply &reply) {
            std::function<void(ArtworkReply)> done = m_pending.take(requestId);
            if (!done)
                done = m_kept.take(requestId);
            if (done)
                done(reply);
        });
}

AssetReplyRouter::~AssetReplyRouter()
{
    QObject::disconnect(m_conn);
    m_pending.clear();
    m_kept.clear();
}

void AssetReplyRouter::setDeviceId(const QString &deviceId)
{
    m_deviceId = deviceId.trimmed();
}

void AssetReplyRouter::setDeviceIdProvider(std::function<QString()> provider)
{
    m_deviceIdProvider = std::move(provider);
}

QString AssetReplyRouter::deviceId() const
{
    if (m_deviceIdProvider) {
        const QString dynamicId = m_deviceIdProvider().trimmed();
        if (!dynamicId.isEmpty())
            return dynamicId;
    }
    return m_deviceId;
}

void AssetReplyRouter::remember(const QString &id, std::function<void(ArtworkReply)> done,
                                Lifetime lifetime)
{
    if (id.isEmpty() || !done)
        return;
    if (lifetime == Lifetime::Kept)
        m_kept.insert(id, std::move(done));
    else
        m_pending.insert(id, std::move(done));
}

QString AssetReplyRouter::get(const QUrl &url, const QString &bearer,
                              std::function<void(ArtworkReply)> done)
{
    const QString dev = deviceId();
    const QString id = dev.isEmpty()
        ? m_transport.get(url, bearer)
        : m_transport.getWithDevice(url, bearer, dev);
    remember(id, std::move(done), Lifetime::Cancellable);
    return id;
}

QString AssetReplyRouter::post(const QUrl &url, const QString &bearer, const QByteArray &json,
                               std::function<void(ArtworkReply)> done, Lifetime lifetime)
{
    const QString dev = deviceId();
    const QString id = dev.isEmpty()
        ? m_transport.post(url, bearer, json)
        : m_transport.postWithDevice(url, bearer, json, dev);
    remember(id, std::move(done), lifetime);
    return id;
}

QString AssetReplyRouter::patch(const QUrl &url, const QString &bearer, const QByteArray &json,
                                std::function<void(ArtworkReply)> done)
{
    const QString id = m_transport.patch(url, bearer, json);
    remember(id, std::move(done), Lifetime::Cancellable);
    return id;
}

QString AssetReplyRouter::destroy(const QUrl &url, const QString &bearer,
                                  std::function<void(ArtworkReply)> done)
{
    const QString id = m_transport.destroy(url, bearer);
    remember(id, std::move(done), Lifetime::Cancellable);
    return id;
}

void AssetReplyRouter::cancel(const QString &requestId)
{
    m_pending.remove(requestId);
    m_kept.remove(requestId);
}

void AssetReplyRouter::cancelAll()
{
    // The chain's requests only. A kept request - today, a login the other
    // channels of this session are waiting on - is not this chain's to drop.
    m_pending.clear();
}

int AssetReplyRouter::pendingCount() const
{
    return m_pending.size();
}

// AUTOMOC does not moc AssetTransportSignals from the header alone.
#include "moc_IAssetTransport.cpp"
