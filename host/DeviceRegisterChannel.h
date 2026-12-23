#pragma once

#include "AssetReplyRouter.h"

#include <QString>
#include <functional>

class IAssetTransport;

/// Ids and auth token from a successful device register. Empty when the call failed.
struct Registration
{
    QString deviceId;
    QString userId;
    QString homeScopeId;
    QString token;
    QString displayName;
};

/// Posts an invite code to the device-register route.
///
/// The caller owns persistence and any environment lookup. This type does neither.
class DeviceRegisterChannel
{
public:
    explicit DeviceRegisterChannel(IAssetTransport &transport);

    void setBaseUrl(const QString &url);
    QString baseUrl() const { return m_baseUrl; }
    IAssetTransport &transport() const { return m_transport; }

    /// `inviteCode` is the only code this call sends. `done` runs when the
    /// attempt finishes. A second call while one is in flight is ignored.
    void registerDevice(const QString &inviteCode, const QString &label, const QString &platform,
                        std::function<void(const Registration &, const QString &error)> done = {});

    void registerDevice(const QString &travelerName, const QString &inviteCode,
                        const QString &label, const QString &platform,
                        const QString &serverUrlOverride,
                        std::function<void(const Registration &, const QString &error)> done = {});

    bool inFlight() const;
    QString lastError() const;

private:
    void fail(const QString &error,
              const std::function<void(const Registration &, const QString &)> &done);
    void finish(const ArtworkReply &reply, const QString &requestedName);

    IAssetTransport &m_transport;
    AssetReplyRouter m_router;
    std::function<void(const Registration &, const QString &)> m_done;
    QString m_baseUrl;
    bool m_inFlight{false};
    QString m_lastError;
};
