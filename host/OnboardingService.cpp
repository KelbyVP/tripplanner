#include "OnboardingService.h"

#include <QSettings>

OnboardingService::OnboardingService(DeviceRegisterChannel &channel)
    : m_channel(channel)
{
}

bool OnboardingService::hasCredentials() const
{
    return !deviceId().isEmpty() && !userId().isEmpty();
}

QString OnboardingService::userId() const
{
    const QSettings settings;
    return settings.value(QStringLiteral("tp_user_id")).toString().trimmed();
}

QString OnboardingService::deviceId() const
{
    const QSettings settings;
    return settings.value(QStringLiteral("tp_device_id")).toString().trimmed();
}

QString OnboardingService::homeScopeId() const
{
    const QSettings settings;
    return settings.value(QStringLiteral("tp_home_scope_id")).toString().trimmed();
}

QString OnboardingService::authToken() const
{
    const QSettings settings;
    return settings.value(QStringLiteral("tp_auth_token")).toString().trimmed();
}

QString OnboardingService::displayName() const
{
    const QSettings settings;
    return settings.value(QStringLiteral("display_name")).toString();
}

QString OnboardingService::travelerKey() const
{
    const QSettings settings;
    return settings.value(QStringLiteral("tp_traveler_key")).toString().trimmed().toLower();
}

void OnboardingService::clearCredentials()
{
    QSettings settings;
    for (const char *key : {"tp_user_id", "tp_device_id", "tp_home_scope_id", "tp_auth_token"}) {
        settings.remove(QLatin1String(key));
    }
    settings.sync();
}

void OnboardingService::rememberOfflineTraveler(const QString &userId, const QString &deviceId,
                                                const QString &travelerKey, const QString &displayName,
                                                const QString &deviceModel)
{
    QSettings settings;
    settings.setValue(QStringLiteral("tp_user_id"), userId);
    settings.setValue(QStringLiteral("tp_device_id"), deviceId);
    settings.setValue(QStringLiteral("tp_traveler_key"), travelerKey);
    settings.setValue(QStringLiteral("display_name"), displayName);
    settings.setValue(QStringLiteral("tp_device_model"), deviceModel);
    settings.sync();
}

void OnboardingService::remember(const Registration &registration)
{
    QSettings settings;
    settings.setValue(QStringLiteral("tp_device_id"), registration.deviceId);
    settings.setValue(QStringLiteral("tp_user_id"), registration.userId);
    if (!registration.homeScopeId.trimmed().isEmpty())
        settings.setValue(QStringLiteral("tp_home_scope_id"), registration.homeScopeId.trimmed());
    if (!registration.token.trimmed().isEmpty())
        settings.setValue(QStringLiteral("tp_auth_token"), registration.token.trimmed());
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
