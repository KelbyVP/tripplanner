#pragma once

#include "DeviceRegisterChannel.h"
#include "TokenProtection.h"

#include <functional>

/// Persists a Registration (including JWT token and home_scope) and starts
/// the register call. The channel stays free of stored credentials.
class OnboardingService
{
public:
    explicit OnboardingService(DeviceRegisterChannel &channel,
                              TokenCodec codec = TokenCodec::platform());
    void setTokenCodec(const TokenCodec &codec) { m_codec = codec; }
    const TokenCodec &tokenCodec() const { return m_codec; }
    static OnboardingService *instance();

    DeviceRegisterChannel &channel() { return m_channel; }
    const DeviceRegisterChannel &channel() const { return m_channel; }

    bool hasCredentials() const;
    bool hasToken() const;
    QString userId() const;
    QString deviceId() const;
    QString homeScopeId() const;
    QString authToken() const;
    bool updateAuthToken(const QString &newToken, QString *error = nullptr);
    static bool updateStoredAuthToken(const QString &newToken, QString *error = nullptr);
    static bool updateStoredAuthToken(const TokenCodec &codec, const QString &newToken,
                                      QString *error = nullptr);
    static QString storedAuthToken();
    static QString storedDeviceId();

    QString serverUrl() const;
    void setServerUrl(const QString &url);
    bool hasExplicitServerUrl() const;
    QString effectiveServerUrl(const QString &envUrl = QString()) const;

    QString backupDecision() const;
    void setBackupDecision(const QString &decision);
    bool needsBackupDecision() const;

    QString displayName() const;
    QString travelerKey() const;
    void clearCredentials();
    void rememberOfflineTraveler(const QString &userId, const QString &deviceId,
                                 const QString &travelerKey, const QString &displayName,
                                 const QString &deviceModel);

    void redeem(const QString &inviteCode, const QString &label, const QString &platform,
                std::function<void(const Registration &, const QString &error)> done);

    void redeem(const QString &travelerName, const QString &inviteCode,
                const QString &label, const QString &platform,
                const QString &serverUrlOverride,
                std::function<void(const Registration &, const QString &error)> done);

private:
    bool remember(const Registration &registration, QString *error = nullptr);

    DeviceRegisterChannel &m_channel;
    TokenCodec m_codec;
};
