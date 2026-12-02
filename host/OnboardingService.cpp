#include "OnboardingService.h"

#include <QSettings>

OnboardingService::OnboardingService(DeviceRegisterChannel &channel)
    : m_channel(channel)
{
}

bool OnboardingService::hasCredentials() const
{
    QSettings settings;
    const QString deviceId = settings.value(QStringLiteral("tp_device_id")).toString();
    const QString userId = settings.value(QStringLiteral("tp_user_id")).toString();
    return !deviceId.isEmpty() && !userId.isEmpty();
}

void OnboardingService::remember(const Registration &registration)
{
    QSettings settings;
    settings.setValue(QStringLiteral("tp_device_id"), registration.deviceId);
    settings.setValue(QStringLiteral("tp_user_id"), registration.userId);
    settings.sync();
}

void OnboardingService::redeem(const QString &inviteCode, const QString &label,
                               const QString &platform,
                               std::function<void(const Registration &, const QString &error)> done)
{
    m_channel.registerDevice(inviteCode, label, platform,
                             [this, done = std::move(done)](const Registration &registration,
                                                            const QString &error) {
                                 if (error.isEmpty())
                                     remember(registration);
                                 if (done)
                                     done(registration, error);
                             });
}
