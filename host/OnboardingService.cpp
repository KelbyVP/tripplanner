#include "OnboardingService.h"
#include "ProductionEndpoints.h"

#include <QSettings>
#include <QUuid>

OnboardingService::OnboardingService(DeviceRegisterChannel &channel,
                                     TokenCodec codec)
    : m_channel(channel)
    , m_codec(std::move(codec))
{
}

bool OnboardingService::hasCredentials() const
{
    return !deviceId().isEmpty() && !userId().isEmpty();
}

bool OnboardingService::hasToken() const
{
    return !authToken().isEmpty();
}

QString OnboardingService::userId() const
{
    const QSettings settings;
    return settings.value(QStringLiteral("tp_user_id")).toString().trimmed();
}

QString OnboardingService::deviceId() const
{
    return storedDeviceId();
}

QString OnboardingService::storedDeviceId()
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
    const QString stored = settings.value(QStringLiteral("tp_auth_token")).toString();
    QString plain;
    if (!m_codec.open(stored, &plain))
        return {};
    return plain.trimmed();
}

QString OnboardingService::storedAuthToken()
{
    const QSettings settings;
    const QString stored = settings.value(QStringLiteral("tp_auth_token")).toString();
    QString plain;
    if (!TokenCodec::platform().open(stored, &plain))
        return {};
    return plain.trimmed();
}

bool OnboardingService::updateAuthToken(const QString &newToken, QString *error)
{
    return updateStoredAuthToken(m_codec, newToken, error);
}

bool OnboardingService::updateStoredAuthToken(const QString &newToken, QString *error)
{
    return updateStoredAuthToken(TokenCodec::platform(), newToken, error);
}

bool OnboardingService::updateStoredAuthToken(const TokenCodec &codec,
                                              const QString &newToken,
                                              QString *error)
{
    if (error)
        error->clear();
    QSettings settings;
    const QString trimmed = newToken.trimmed();
    if (trimmed.isEmpty()) {
        settings.remove(QStringLiteral("tp_auth_token"));
        settings.sync();
        if (settings.status() != QSettings::NoError) {
            if (error)
                *error = QStringLiteral("could not clear stored login token");
            return false;
        }
        return true;
    }
    QString sealed;
    QString sealError;
    if (!codec.seal(trimmed, &sealed, &sealError) || sealed.trimmed().isEmpty()) {
        if (error) {
            *error = sealError.isEmpty()
                ? QStringLiteral("could not protect login token before storing it")
                : sealError;
        }
        return false;
    }
    settings.setValue(QStringLiteral("tp_auth_token"), sealed);
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        if (error)
            *error = QStringLiteral("could not persist login token");
        return false;
    }
    return true;
}

QString OnboardingService::serverUrl() const
{
    const QSettings settings;
    QString url = settings.value(QStringLiteral("tp_server_url")).toString().trimmed();
    while (url.endsWith(QLatin1Char('/')))
        url.chop(1);
    return url;
}

void OnboardingService::setServerUrl(const QString &url)
{
    QSettings settings;
    QString trimmed = url.trimmed();
    while (trimmed.endsWith(QLatin1Char('/')))
        trimmed.chop(1);
    if (trimmed.isEmpty())
        settings.remove(QStringLiteral("tp_server_url"));
    else
        settings.setValue(QStringLiteral("tp_server_url"), trimmed);
    settings.sync();
}

bool OnboardingService::hasExplicitServerUrl() const
{
    return !serverUrl().isEmpty();
}

QString OnboardingService::effectiveServerUrl(const QString &envUrl) const
{
    QString env = envUrl.trimmed();
    while (env.endsWith(QLatin1Char('/')))
        env.chop(1);
    if (!env.isEmpty())
        return env;
    const QString persisted = serverUrl();
    if (!persisted.isEmpty())
        return persisted;
    return QString::fromLatin1(kDefaultServerUrl);
}

QString OnboardingService::backupDecision() const
{
    const QSettings settings;
    return settings.value(QStringLiteral("tp_backup_decision")).toString().trimmed();
}

void OnboardingService::setBackupDecision(const QString &decision)
{
    QSettings settings;
    const QString trimmed = decision.trimmed();
    if (trimmed.isEmpty())
        settings.remove(QStringLiteral("tp_backup_decision"));
    else
        settings.setValue(QStringLiteral("tp_backup_decision"), trimmed);
    settings.sync();
}

bool OnboardingService::needsBackupDecision() const
{
    return backupDecision() == QLatin1String("pending");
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
    for (const char *key : {"tp_user_id", "tp_device_id", "tp_home_scope_id",
                            "tp_auth_token", "tp_backup_decision"}) {
        settings.remove(QLatin1String(key));
    }
    settings.sync();
}

void OnboardingService::rememberOfflineTraveler(const QString &userId, const QString &deviceId,
                                                const QString &travelerKey, const QString &displayName,
                                                const QString &deviceModel)
{
    QSettings settings;
    const QString effectiveDevice = !deviceId.trimmed().isEmpty()
        ? deviceId.trimmed()
        : QStringLiteral("dev_") + QUuid::createUuid().toString(QUuid::Id128);
    settings.setValue(QStringLiteral("tp_user_id"), userId);
    settings.setValue(QStringLiteral("tp_device_id"), effectiveDevice);
    settings.setValue(QStringLiteral("tp_traveler_key"), travelerKey);
    settings.setValue(QStringLiteral("display_name"), displayName);
    settings.setValue(QStringLiteral("tp_device_model"), deviceModel);
    settings.remove(QStringLiteral("tp_backup_decision"));
    settings.sync();
}

bool OnboardingService::remember(const Registration &registration, QString *error)
{
    if (error)
        error->clear();
    const QString token = registration.token.trimmed();
    QString sealedToken;
    QString sealError;
    if (!token.isEmpty()
        && (!m_codec.seal(token, &sealedToken, &sealError)
            || sealedToken.trimmed().isEmpty())) {
        if (error) {
            *error = sealError.isEmpty()
                ? QStringLiteral("could not protect login token before storing it")
                : sealError;
        }
        return false;
    }
    QSettings settings;
    settings.setValue(QStringLiteral("tp_device_id"), registration.deviceId);
    settings.setValue(QStringLiteral("tp_user_id"), registration.userId);
    if (!registration.homeScopeId.trimmed().isEmpty())
        settings.setValue(QStringLiteral("tp_home_scope_id"), registration.homeScopeId.trimmed());
    if (!token.isEmpty())
        settings.setValue(QStringLiteral("tp_auth_token"), sealedToken);
    if (!registration.displayName.trimmed().isEmpty()) {
        const QString name = registration.displayName.trimmed();
        settings.setValue(QStringLiteral("display_name"), name);
        settings.setValue(QStringLiteral("tp_traveler_key"), name.toLower());
    }
    const QString existingDecision = settings.value(QStringLiteral("tp_backup_decision")).toString().trimmed();
    if (existingDecision != QLatin1String("connected") && existingDecision != QLatin1String("declined"))
        settings.setValue(QStringLiteral("tp_backup_decision"), QStringLiteral("pending"));
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        if (error)
            *error = QStringLiteral("could not persist registration credentials");
        return false;
    }
    return true;
}

void OnboardingService::redeem(const QString &inviteCode, const QString &label,
                               const QString &platform,
                               std::function<void(const Registration &, const QString &error)> done)
{
    redeem(QString(), inviteCode, label, platform, QString(), std::move(done));
}

void OnboardingService::redeem(const QString &travelerName, const QString &inviteCode,
                               const QString &label, const QString &platform,
                               const QString &serverUrlOverride,
                               std::function<void(const Registration &, const QString &error)> done)
{
    const QString trimmedOverride = serverUrlOverride.trimmed();
    if (!trimmedOverride.isEmpty()
        && trimmedOverride != QString::fromLatin1(kDefaultServerUrl)) {
        setServerUrl(trimmedOverride);
    }
    m_channel.registerDevice(travelerName, inviteCode, label, platform, trimmedOverride,
                             [this, done = std::move(done)](const Registration &registration,
                                                            const QString &error) {
                                 if (error.isEmpty()) {
                                     QString storeError;
                                     if (!remember(registration, &storeError)) {
                                         if (done)
                                             done(registration, storeError);
                                         return;
                                     }
                                 }
                                 if (done)
                                     done(registration, error);
                             });
}
