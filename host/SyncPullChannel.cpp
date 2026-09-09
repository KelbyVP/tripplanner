#include "SyncPullChannel.h"

#include "AssetChannel.h"

SyncPullChannel::SyncPullChannel(IAssetTransport &/*transport*/,
                                 std::function<QString()> bearer,
                                 AssetChannel *channel)
    : m_channel(channel)
    , m_bearer(std::move(bearer))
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

void SyncPullChannel::setChannel(AssetChannel *channel)
{
    m_channel = channel;
}

bool SyncPullChannel::inFlight() const
{
    if (m_inFlight)
        return true;
    return m_channel && m_channel->packInFlight();
}

QString SyncPullChannel::lastError() const
{
    if (!m_lastError.isEmpty())
        return m_lastError;
    return m_channel ? m_channel->packLastError() : QString();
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
}
