#include "AssetReplyRouter.h"

namespace {

bool isAuthEndpoint(const QUrl &url)
{
    const QString path = url.path();
    return path.endsWith(QLatin1String("/auth-refresh"))
        || path.endsWith(QLatin1String("/auth-with-password"));
}

} // namespace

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
    if (m_alive)
        *m_alive = false;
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

void AssetReplyRouter::setUnauthorizedRefreshHandler(UnauthorizedRefreshFn handler)
{
    m_unauthorizedRefresh = std::move(handler);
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

QString AssetReplyRouter::dispatch(Verb verb, const QUrl &url, const QString &bearer,
                                   const QByteArray &json,
                                   std::function<void(ArtworkReply)> done,
                                   Lifetime lifetime, bool allowUnauthorizedRetry)
{
    const QString dev = deviceId();
    QString id;
    switch (verb) {
    case Verb::Get:
        id = dev.isEmpty()
            ? m_transport.get(url, bearer)
            : m_transport.getWithDevice(url, bearer, dev);
        break;
    case Verb::Post:
        id = dev.isEmpty()
            ? m_transport.post(url, bearer, json)
            : m_transport.postWithDevice(url, bearer, json, dev);
        break;
    case Verb::Patch:
        if (!dev.isEmpty())
            m_transport.setDeviceId(dev);
        id = m_transport.patch(url, bearer, json);
        break;
    case Verb::Delete:
        if (!dev.isEmpty())
            m_transport.setDeviceId(dev);
        id = m_transport.destroy(url, bearer);
        break;
    }

    if (!allowUnauthorizedRetry || !m_unauthorizedRefresh
        || bearer.trimmed().isEmpty() || isAuthEndpoint(url)) {
        remember(id, std::move(done), lifetime);
        return id;
    }

    const std::shared_ptr<bool> alive = m_alive;
    remember(
        id,
        [this, alive, verb, url, bearer, json, lifetime,
         userDone = std::move(done)](const ArtworkReply &reply) mutable {
            if (!alive || !*alive)
                return;
            if (reply.status != 401 || !m_unauthorizedRefresh) {
                if (userDone)
                    userDone(reply);
                return;
            }
            m_unauthorizedRefresh(
                bearer,
                [this, alive, verb, url, json, lifetime, reply,
                 userDone = std::move(userDone)](const QString &freshBearer) mutable {
                    if (!alive || !*alive)
                        return;
                    if (freshBearer.trimmed().isEmpty()) {
                        if (userDone)
                            userDone(reply);
                        return;
                    }
                    dispatch(verb, url, freshBearer.trimmed(), json,
                             std::move(userDone), lifetime, false);
                });
        },
        lifetime);
    return id;
}

QString AssetReplyRouter::get(const QUrl &url, const QString &bearer,
                              std::function<void(ArtworkReply)> done)
{
    return dispatch(Verb::Get, url, bearer, QByteArray(), std::move(done),
                    Lifetime::Cancellable, true);
}

QString AssetReplyRouter::post(const QUrl &url, const QString &bearer, const QByteArray &json,
                               std::function<void(ArtworkReply)> done, Lifetime lifetime)
{
    return dispatch(Verb::Post, url, bearer, json, std::move(done), lifetime, true);
}

QString AssetReplyRouter::patch(const QUrl &url, const QString &bearer, const QByteArray &json,
                                std::function<void(ArtworkReply)> done)
{
    return dispatch(Verb::Patch, url, bearer, json, std::move(done),
                    Lifetime::Cancellable, true);
}

QString AssetReplyRouter::destroy(const QUrl &url, const QString &bearer,
                                  std::function<void(ArtworkReply)> done)
{
    return dispatch(Verb::Delete, url, bearer, QByteArray(), std::move(done),
                    Lifetime::Cancellable, true);
}

void AssetReplyRouter::cancel(const QString &requestId)
{
    m_pending.remove(requestId);
    m_kept.remove(requestId);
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
