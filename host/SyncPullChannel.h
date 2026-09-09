#pragma once

#include <functional>
#include <QString>

class IAssetTransport;
class AssetChannel;

/// Pulls packing plans from the server into local storage and memory
/// (TDD 01 step 3.6 remainder, cross-device sync pull).
///
/// Triggers: ArtworkSession start, pack refresh, push settle.
///
/// In-flight requests are skipped to avoid redundant fetches.
/// Responses with status 200 and valid rev + item_states update last-good;
/// non-200 and missing rev do not overwrite good cache.
class SyncPullChannel
{
public:
    SyncPullChannel(IAssetTransport &transport, std::function<QString()> bearer,
                    AssetChannel *channel = nullptr);
    explicit SyncPullChannel(AssetChannel *channel = nullptr);

    void setBaseUrl(const QString &url);
    void setChannel(AssetChannel *channel);

    void pull();
    bool inFlight() const;
    QString lastError() const;

private:
    AssetChannel *m_channel{nullptr};
    std::function<QString()> m_bearer;
    QString m_baseUrl;
    bool m_inFlight{false};
    QString m_lastError;
};
