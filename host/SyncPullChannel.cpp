#include "SyncPullChannel.h"

#include "AssetChannel.h"
#include "AssetReplyRouter.h"

#include <QJsonDocument>
#include <QUrl>

namespace {

/// The one route that reads the twinned synced set back (step 3.6 remainder).
const QLatin1StringView kPullPath("/api/tp/sync/pull");

} // namespace

SyncPullChannel::SyncPullChannel(IAssetTransport &transport,
                                 std::function<QString()> bearer,
                                 AssetChannel *channel)
    : m_channel(channel)
    , m_bearer(std::move(bearer))
    , m_transport(&transport)
{
}

SyncPullChannel::SyncPullChannel(AssetChannel *channel)
    : m_channel(channel)
{
}

void SyncPullChannel::setBaseUrl(const QString &url)
{
    m_baseUrl = url;
}

void SyncPullChannel::setDeviceId(const QString &deviceId)
{
    m_deviceId = deviceId.trimmed();
    if (m_router)
        m_router->setDeviceId(m_deviceId);
}

void SyncPullChannel::setChannel(AssetChannel *channel)
{
    m_channel = channel;
}

void SyncPullChannel::setPulledHook(std::function<void()> hook)
{
    m_pulledHook = std::move(hook);
}

bool SyncPullChannel::inFlight() const
{
    if (m_inFlight || m_routeInFlight)
        return true;
    return m_channel && m_channel->packInFlight();
}

QString SyncPullChannel::lastError() const
{
    if (!m_lastError.isEmpty())
        return m_lastError;
    return m_channel ? m_channel->packLastError() : QString();
}

QString SyncPullChannel::pullLastError() const
{
    return m_routeError;
}

QStringList SyncPullChannel::pulledCollections() const
{
    return m_pulledNames;
}

QJsonArray SyncPullChannel::pulledRows(const QString &collection) const
{
    return m_pulled.value(collection);
}

QJsonArray SyncPullChannel::pulledDeleted(const QString &collection) const
{
    return m_pulledDeleted.value(collection);
}

void SyncPullChannel::pull()
{
    if (!m_channel) {
        m_lastError = QStringLiteral("no channel configured");
        return;
    }

    const QString effectiveUrl = !m_baseUrl.trimmed().isEmpty()
        ? m_baseUrl.trimmed()
        : m_channel->baseUrl().trimmed();

    if (effectiveUrl.isEmpty()) {
        m_lastError = QStringLiteral("no server address; the writes are still here");
        return;
    }

    if (m_channel->baseUrl().trimmed().isEmpty())
        m_channel->setBaseUrl(effectiveUrl);

    const QString bearer = m_bearer ? m_bearer() : m_channel->token();
    if (bearer.isEmpty() && m_channel->token().isEmpty() && m_channel->password().isEmpty()) {
        m_lastError = QStringLiteral("not signed in yet; the writes are still here");
        return;
    }

    if (inFlight())
        return;

    m_lastError.clear();
    m_inFlight = true;
    m_channel->ensurePack();
    m_inFlight = false;

    pullRoute(bearer);
}

void SyncPullChannel::pullRoute(const QString &bearer)
{
    // Not signed in yet. Nothing was sent, so nothing is owed: the pack pull
    // authenticated for itself, and the next pull asks the bearer again - a
    // token the first pull's auth produced is the one it goes out under.
    if (bearer.isEmpty())
        return;
    if (m_routeInFlight)
        return;

    if (!m_router) {
        // Built on first send, from the transport this class was given or the
        // channel's own - one router for the life of this object, so its
        // destructor is the one place that disconnects.
        m_router = std::make_unique<AssetReplyRouter>(
            m_transport ? *m_transport : m_channel->transport());
        if (!m_deviceId.isEmpty())
            m_router->setDeviceId(m_deviceId);
    }

    const QString base = !m_baseUrl.trimmed().isEmpty() ? m_baseUrl.trimmed()
                                                        : m_channel->baseUrl().trimmed();
    QUrl url(base);
    url.setPath(QString(kPullPath));

    // This attempt has an address and a token, so whatever stopped the last
    // one is answered - the same rule the push channel keeps.
    m_routeError.clear();
    m_routeInFlight = true;
    m_router->get(url, bearer, [this](ArtworkReply reply) {
        finishRoute(reply);
    });
}

void SyncPullChannel::finishRoute(const ArtworkReply &reply)
{
    m_routeInFlight = false;

    if (reply.status != 200) {
        m_pulled.clear();
        m_pulledDeleted.clear();
        m_pulledNames.clear();
        m_routeError = reply.error.isEmpty()
            ? QStringLiteral("the server answered %1; nothing pulled").arg(reply.status)
            : reply.error;
        return;
    }

    const QJsonObject body = QJsonDocument::fromJson(reply.body).object();
    const QJsonArray collections = body.value(QStringLiteral("collections")).toArray();
    if (collections.isEmpty()) {
        // A 200 whose body says nothing is not "nothing to pull". Dropping the
        // answer here would report a proxy's error page as an empty sync.
        m_pulled.clear();
        m_pulledDeleted.clear();
        m_pulledNames.clear();
        m_routeError =
            QStringLiteral("the server's answer named no collection; nothing pulled");
        return;
    }

    QStringList names;
    QMap<QString, QJsonArray> pulled;
    QMap<QString, QJsonArray> deletedByCollection;
    for (const QJsonValue &value : collections) {
        const QJsonObject line = value.toObject();
        const QString name = line.value(QStringLiteral("collection")).toString().trimmed();
        if (name.isEmpty() || !line.value(QStringLiteral("rows")).isArray()) {
            m_pulled.clear();
            m_pulledDeleted.clear();
            m_pulledNames.clear();
            m_routeError =
                QStringLiteral("the server's answer named a collection without rows; nothing pulled");
            return;
        }
        names.append(name);
        pulled.insert(name, line.value(QStringLiteral("rows")).toArray());
        QJsonArray del = line.value(QStringLiteral("deleted")).toArray();
        if (del.isEmpty())
            del = line.value(QStringLiteral("tombstones")).toArray();
        if (!del.isEmpty())
            deletedByCollection.insert(name, del);
    }
    m_pulledNames = names;
    m_pulled = pulled;
    m_pulledDeleted = deletedByCollection;
    m_routeError.clear();

    if (m_pulledHook)
        m_pulledHook();
}
