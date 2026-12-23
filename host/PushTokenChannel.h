#pragma once

#include "AssetReplyRouter.h"

#include <QString>
#include <functional>

class IAssetTransport;
class SyncPushChannel;
class WriteQueue;

/// Registers and rotates this device's FCM push token in `push_tokens`
/// through `POST /api/tp/sync/push` (or an attached `WriteQueue` + `SyncPushChannel`),
/// stamping `X-TP-Device`.
class PushTokenChannel
{
public:
    explicit PushTokenChannel(IAssetTransport &transport,
                              std::function<QString()> bearer = {});

    void setBaseUrl(const QString &url);
    void setDeviceId(const QString &deviceId);
    void setScopeId(const QString &scopeId);
    void setPlatform(const QString &platform);
    void setBearerProvider(std::function<QString()> bearer);
    void setWriteQueue(WriteQueue *queue, SyncPushChannel *push = nullptr);

    /// Reads `TP_FCM_TOKEN` (or Android JNI token when supplied via `setSuppliedToken`)
    /// and registers it when non-empty.
    void registerFromEnvironment(
        std::function<void(bool ok, const QString &error)> done = {});

    /// Registers or rotates an explicit FCM token.
    void registerToken(
        const QString &fcmToken,
        std::function<void(bool ok, const QString &error)> done = {});

    /// Called by Android JNI bridge when FirebaseMessaging issues a token.
    static void setSuppliedToken(const QString &token);
    static QString suppliedToken();
    static QString recordIdForDevice(const QString &deviceId);

    bool inFlight() const { return m_inFlight; }
    QString lastRegisteredToken() const { return m_lastRegisteredToken; }
    QString lastError() const { return m_lastError; }

private:
    AssetReplyRouter m_router;
    std::function<QString()> m_bearer;
    WriteQueue *m_queue{nullptr};
    SyncPushChannel *m_push{nullptr};
    QString m_baseUrl;
    QString m_deviceId;
    QString m_scopeId;
    QString m_platform;
    QString m_lastRegisteredToken;
    QString m_lastError;
    int m_knownRev{0};
    bool m_inFlight{false};
};
