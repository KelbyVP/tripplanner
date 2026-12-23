#include "OnboardingService.h"
#include "ProductionEndpoints.h"

#include <QByteArray>
#include <QSettings>
#include <QUuid>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dpapi.h>
#endif

namespace {

const QLatin1StringView kDpapiPrefix("dpapi:");

QString protectAuthToken(const QString &plain)
{
    const QString trimmed = plain.trimmed();
    if (trimmed.isEmpty())
        return {};
#ifdef Q_OS_WIN
    const QByteArray utf8 = trimmed.toUtf8();
    DATA_BLOB inBlob{};
    inBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(utf8.constData()));
    inBlob.cbData = static_cast<DWORD>(utf8.size());
    DATA_BLOB outBlob{};
    if (CryptProtectData(&inBlob, nullptr, nullptr, nullptr, nullptr,
                         CRYPTPROTECT_UI_FORBIDDEN, &outBlob)) {
        const QByteArray encrypted(reinterpret_cast<const char *>(outBlob.pbData),
                                   static_cast<int>(outBlob.cbData));
        LocalFree(outBlob.pbData);
        return QString(kDpapiPrefix) + QString::fromLatin1(encrypted.toBase64());
    }
#endif
    return trimmed;
}

QString unprotectAuthToken(const QString &stored)
{
    const QString trimmed = stored.trimmed();
    if (trimmed.isEmpty())
        return {};
    if (!trimmed.startsWith(kDpapiPrefix))
        return trimmed;
#ifdef Q_OS_WIN
    const QByteArray decoded = QByteArray::fromBase64(
        trimmed.mid(kDpapiPrefix.size()).toLatin1(),
        QByteArray::AbortOnBase64DecodingErrors);
    if (decoded.isEmpty())
        return {};
    DATA_BLOB inBlob{};
    inBlob.pbData = reinterpret_cast<BYTE *>(const_cast<char *>(decoded.constData()));
    inBlob.cbData = static_cast<DWORD>(decoded.size());
    DATA_BLOB outBlob{};
    if (!CryptUnprotectData(&inBlob, nullptr, nullptr, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &outBlob)) {
        return {};
    }
    const QString plain = QString::fromUtf8(reinterpret_cast<const char *>(outBlob.pbData),
                                            static_cast<int>(outBlob.cbData));
    LocalFree(outBlob.pbData);
    return plain.trimmed();
#else
    return {};
#endif
}

} // namespace

OnboardingService::OnboardingService(DeviceRegisterChannel &channel)
    : m_channel(channel)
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
    return storedAuthToken();
}

QString OnboardingService::storedAuthToken()
{
    const QSettings settings;
    return unprotectAuthToken(settings.value(QStringLiteral("tp_auth_token")).toString());
}

void OnboardingService::updateAuthToken(const QString &newToken)
{
    updateStoredAuthToken(newToken);
}

void OnboardingService::updateStoredAuthToken(const QString &newToken)
{
    QSettings settings;
    const QString trimmed = newToken.trimmed();
    if (trimmed.isEmpty())
        settings.remove(QStringLiteral("tp_auth_token"));
    else
        settings.setValue(QStringLiteral("tp_auth_token"), protectAuthToken(trimmed));
    settings.sync();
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

void OnboardingService::remember(const Registration &registration)
{
    QSettings settings;
    settings.setValue(QStringLiteral("tp_device_id"), registration.deviceId);
    settings.setValue(QStringLiteral("tp_user_id"), registration.userId);
    if (!registration.homeScopeId.trimmed().isEmpty())
        settings.setValue(QStringLiteral("tp_home_scope_id"), registration.homeScopeId.trimmed());
    if (!registration.token.trimmed().isEmpty())
        settings.setValue(QStringLiteral("tp_auth_token"), protectAuthToken(registration.token));
    if (!registration.displayName.trimmed().isEmpty()) {
        const QString name = registration.displayName.trimmed();
        settings.setValue(QStringLiteral("display_name"), name);
        settings.setValue(QStringLiteral("tp_traveler_key"), name.toLower());
    }
    const QString existingDecision = settings.value(QStringLiteral("tp_backup_decision")).toString().trimmed();
    if (existingDecision != QLatin1String("connected") && existingDecision != QLatin1String("declined"))
        settings.setValue(QStringLiteral("tp_backup_decision"), QStringLiteral("pending"));
    settings.sync();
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
                                 if (error.isEmpty())
                                     remember(registration);
                                 if (done)
                                     done(registration, error);
                             });
}
