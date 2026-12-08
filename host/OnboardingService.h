#pragma once

#include "DeviceRegisterChannel.h"

#include <functional>

/// Persists a Registration (including JWT token and home_scope) and starts
/// the register call. The channel stays free of stored credentials.
class OnboardingService
{
public:
    explicit OnboardingService(DeviceRegisterChannel &channel);
    static OnboardingService *instance();

    bool hasCredentials() const;
    QString userId() const;
    QString deviceId() const;
    QString homeScopeId() const;
    QString authToken() const;
    QString displayName() const;
    QString travelerKey() const;
    void clearCredentials();
    void rememberOfflineTraveler(const QString &userId, const QString &deviceId,
                                 const QString &travelerKey, const QString &displayName,
                                 const QString &deviceModel);

    void redeem(const QString &inviteCode, const QString &label, const QString &platform,
                std::function<void(const Registration &, const QString &error)> done);

private:
    void remember(const Registration &registration);

    DeviceRegisterChannel &m_channel;
};
