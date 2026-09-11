#pragma once

#include "AssetReplyRouter.h"

#include <QString>
#include <functional>

class IAssetTransport;

/// Registers this device with the server (TDD Phase 3.6 remainder - Slice 2).
///
/// Sends a POST /api/tp/register with an invite code. On success (200), stores
/// the resulting device id and user in QSettings, and fires the continuation.
/// In-flight requests are skipped to avoid redundant fetches.
class DeviceRegisterChannel
{
public:
    DeviceRegisterChannel(IAssetTransport &transport, std::function<void()> onRegistered = nullptr);

    void setBaseUrl(const QString &url);

    /// If code is empty, reads from TP_INVITE_CODE environment variable.
    void registerDevice(const QString &code, const QString &label, const QString &platform);

    bool inFlight() const;
    QString lastError() const;

private:
    void finish(const ArtworkReply &reply);

    AssetReplyRouter m_router;
    std::function<void()> m_onRegistered;
    QString m_baseUrl;
    bool m_inFlight{false};
    QString m_lastError;
};
