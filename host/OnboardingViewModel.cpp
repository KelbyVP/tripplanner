#include "OnboardingViewModel.h"

#include "AppConfig.h"
#include "FixtureRepository.h"
#include "InviteCode.h"
#include "OnboardingService.h"
#include "ProductionEndpoints.h"
#include "platform/NotificationPermission.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QUrl>
#include <QUrlQuery>
#include <QUuid>
#include <QVariantMap>

namespace {

bool hasWordUsed(const QString &error)
{
    const QString lower = error.toLower();
    const QStringList words = lower.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString &w : words) {
        if (w == QLatin1String("used") || w.startsWith(QLatin1String("used,"))
            || w.startsWith(QLatin1String("used.")))
            return true;
    }
    return false;
}

QString translateError(const QString &error)
{
    const QString e = error.trimmed();
    if (e.compare(QLatin1String("no invite code provided"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Enter all 4 words of your invite code.");
    if (e.contains(QLatin1String("different traveler"), Qt::CaseInsensitive)
        || (e.contains(QLatin1String("name"), Qt::CaseInsensitive)
            && e.contains(QLatin1String("match"), Qt::CaseInsensitive))) {
        return QStringLiteral("This code is for a different traveler.");
    }
    if (e.contains(QLatin1String("redeem"), Qt::CaseInsensitive) || hasWordUsed(e))
        return QStringLiteral("That code was already used.");
    if (e.contains(QLatin1String("know"), Qt::CaseInsensitive)
        || e.contains(QLatin1String("carries that code"), Qt::CaseInsensitive)
        || e.contains(QLatin1String("invalid code"), Qt::CaseInsensitive))
        return QStringLiteral("We do not know that code. Check each word.");
    if (e.contains(QLatin1String("login token"), Qt::CaseInsensitive)
        || e.contains(QLatin1String("DPAPI"), Qt::CaseInsensitive)
        || e.contains(QLatin1String("protect"), Qt::CaseInsensitive)
        || e.contains(QLatin1String("persist"), Qt::CaseInsensitive))
        return e;
    return QStringLiteral("No connection. Check Wi-Fi or cellular.");
}

QString slugifyTravelerName(const QString &raw)
{
    const QString lower = raw.trimmed().toLower();
    QString out;
    out.reserve(lower.size());
    bool lastDash = false;
    for (const QChar ch : lower) {
        const ushort u = ch.unicode();
        if ((u >= 'a' && u <= 'z') || (u >= '0' && u <= '9')) {
            out.append(ch);
            lastDash = false;
        } else if (!out.isEmpty() && !lastDash) {
            out.append(QLatin1Char('-'));
            lastDash = true;
        }
    }
    while (out.endsWith(QLatin1Char('-')))
        out.chop(1);
    return out.isEmpty() ? QStringLiteral("traveler") : out;
}

QString errorMessageFromReply(const ArtworkReply &reply, const QString &fallback)
{
    const QJsonObject obj = QJsonDocument::fromJson(reply.body).object();
    const QString msg = obj.value(QStringLiteral("message")).toString().trimmed();
    if (!msg.isEmpty())
        return msg;
    if (!reply.error.trimmed().isEmpty())
        return reply.error.trimmed();
    return fallback;
}

} // namespace

OnboardingViewModel::OnboardingViewModel(OnboardingService &service, QObject *parent)
    : QObject(parent)
    , m_service(service)
    , m_deviceLabel(AppConfig::fromEnvironment().deviceLabel)
{
    m_isOnboarded = m_service.hasCredentials();
    m_needsBackupDecision = m_isOnboarded && m_service.needsBackupDecision();
}

bool OnboardingViewModel::isOnboarded() const
{
    return m_isOnboarded;
}

QString OnboardingViewModel::currentTraveler() const
{
    return m_service.displayName();
}

QString OnboardingViewModel::currentTravelerId() const
{
    return m_service.travelerKey();
}

void OnboardingViewModel::setPendingName(const QString &name)
{
    if (m_pendingName == name)
        return;
    m_pendingName = name;
    emit pendingNameChanged();
}

QString OnboardingViewModel::serverUrl() const
{
    const AppConfig cfg = AppConfig::fromEnvironment();
    const QString envUrl = !cfg.url.isEmpty() ? cfg.url : cfg.travelSyncUrl;
    const QString explicitChannel = m_service.channel().baseUrl().trimmed();
    if (!envUrl.isEmpty())
        return envUrl;
    if (m_service.hasExplicitServerUrl())
        return m_service.serverUrl();
    if (!explicitChannel.isEmpty())
        return explicitChannel;
    return m_service.effectiveServerUrl();
}

void OnboardingViewModel::setServerUrl(const QString &url)
{
    const QString before = serverUrl();
    const QString trimmed = url.trimmed();
    if (trimmed.isEmpty() || trimmed == QString::fromLatin1(kDefaultServerUrl))
        m_service.setServerUrl(QString());
    else
        m_service.setServerUrl(trimmed);
    const AppConfig cfg = AppConfig::fromEnvironment();
    const QString envUrl = !cfg.url.isEmpty() ? cfg.url : cfg.travelSyncUrl;
    m_service.channel().setBaseUrl(m_service.effectiveServerUrl(envUrl));
    if (serverUrl() != before)
        emit serverUrlChanged();
}

void OnboardingViewModel::setDriveBackupActions(DriveConnectFn connectFn, DriveDeclineFn declineFn)
{
    m_driveConnect = std::move(connectFn);
    m_driveDecline = std::move(declineFn);
}

QVariantList OnboardingViewModel::availableTravelers() const
{
    return QVariantList{
        QVariantMap{
            {QStringLiteral("key"), QStringLiteral("kelby")},
            {QStringLiteral("name"), QStringLiteral("Kelby")},
            {QStringLiteral("device"), QStringLiteral("Google Pixel")}
        },
        QVariantMap{
            {QStringLiteral("key"), QStringLiteral("jill")},
            {QStringLiteral("name"), QStringLiteral("Jill")},
            {QStringLiteral("device"), QStringLiteral("Google Pixel")}
        },
        QVariantMap{
            {QStringLiteral("key"), QStringLiteral("clint")},
            {QStringLiteral("name"), QStringLiteral("Clint")},
            {QStringLiteral("device"), QStringLiteral("Samsung Galaxy")}
        },
        QVariantMap{
            {QStringLiteral("key"), QStringLiteral("dawnell")},
            {QStringLiteral("name"), QStringLiteral("Dawnell")},
            {QStringLiteral("device"), QStringLiteral("Samsung Galaxy")}
        }
    };
}

void OnboardingViewModel::exploreOfflineSampleTrip(const QString &travelerName)
{
    const QString trimmed = travelerName.trimmed();
    const QString displayName = trimmed.isEmpty() ? QStringLiteral("Sample Traveler") : trimmed;
    const QString key = slugifyTravelerName(displayName);
    const QString uniqueSuffix = QUuid::createUuid().toString(QUuid::Id128);
    const QString userId = QStringLiteral("usr_offline_") + uniqueSuffix.left(12);
    const QString deviceId = QStringLiteral("dev_") + uniqueSuffix;
    const QString deviceModel = (detectPlatform() == QLatin1String("android"))
        ? QStringLiteral("Android Phone")
        : QStringLiteral("Windows Desktop");

    m_service.rememberOfflineTraveler(userId, deviceId, key, displayName, deviceModel);
    FixtureRepository::instance()->setPackingTravelerId(QStringLiteral("trav_kelby"));

    m_errorMessage.clear();
    emit errorMessageChanged();
    if (m_needsBackupDecision) {
        m_needsBackupDecision = false;
        emit needsBackupDecisionChanged();
    }
    m_isOnboarded = true;
    emit isOnboardedChanged();
    emit currentTravelerChanged();
    NotificationPermission::ensureNotificationPermission();
    emit registrationSucceeded();
}

void OnboardingViewModel::selectTraveler(const QString &travelerKey)
{
    const QString key = travelerKey.trimmed().toLower();
    QString displayName;
    QString deviceModel;
    QString planTravelerId;

    if (key == QLatin1String("kelby")) {
        displayName = QStringLiteral("Kelby");
        deviceModel = QStringLiteral("Google Pixel 10 Pro XL");
        planTravelerId = QStringLiteral("trav_kelby");
    } else if (key == QLatin1String("jill")) {
        displayName = QStringLiteral("Jill");
        deviceModel = QStringLiteral("Google Pixel");
        planTravelerId = QStringLiteral("trav_jill");
    } else if (key == QLatin1String("clint")) {
        displayName = QStringLiteral("Clint");
        deviceModel = QStringLiteral("Samsung Galaxy");
        planTravelerId = QStringLiteral("trav_clint");
    } else if (key == QLatin1String("dawnell")) {
        displayName = QStringLiteral("Dawnell");
        deviceModel = QStringLiteral("Samsung Galaxy");
        planTravelerId = QStringLiteral("trav_dawnell");
    } else {
        displayName = travelerKey.trimmed();
        deviceModel = QStringLiteral("Android Phone");
        planTravelerId = QStringLiteral("trav_") + key;
    }

    const QString userId = QStringLiteral("usr_") + key;
    const QString deviceId = QStringLiteral("dev_") + key + QStringLiteral("_phone");

    m_service.rememberOfflineTraveler(userId, deviceId, key, displayName, deviceModel);

    FixtureRepository::instance()->setPackingTravelerId(planTravelerId);

    m_errorMessage.clear();
    emit errorMessageChanged();
    if (m_needsBackupDecision) {
        m_needsBackupDecision = false;
        emit needsBackupDecisionChanged();
    }
    m_isOnboarded = true;
    emit isOnboardedChanged();
    emit currentTravelerChanged();
    NotificationPermission::ensureNotificationPermission();
    emit registrationSucceeded();
}

bool OnboardingViewModel::inFlight() const
{
    return m_inFlight;
}

QString OnboardingViewModel::errorMessage() const
{
    return m_errorMessage;
}

QString OnboardingViewModel::deviceLabel() const
{
    return m_deviceLabel;
}

void OnboardingViewModel::setDeviceLabel(const QString &label)
{
    if (m_deviceLabel == label)
        return;
    m_deviceLabel = label;
    emit deviceLabelChanged();
}

QString OnboardingViewModel::normalizeCode(const QString &raw)
{
    return InviteCode::normalize(raw).text();
}

void OnboardingViewModel::redeemCode(const QString &code)
{
    redeemCode(m_pendingName, code, QString());
}

void OnboardingViewModel::redeemCode(const QString &travelerName, const QString &code,
                                     const QString &serverUrlOverride)
{
    if (m_inFlight)
        return;

    const QString normalizedCode = InviteCode::normalize(code).text();
    if (normalizedCode.isEmpty()) {
        m_errorMessage = QStringLiteral("Enter all 4 words of your invite code.");
        emit errorMessageChanged();
        return;
    }

    m_lastName = travelerName.trimmed();
    m_lastCode = normalizedCode;
    m_lastServerOverride = serverUrlOverride.trimmed();
    m_errorMessage.clear();
    emit errorMessageChanged();
    m_inFlight = true;
    emit inFlightChanged();

    QPointer<OnboardingViewModel> self(this);
    m_service.redeem(m_lastName, normalizedCode, m_deviceLabel, detectPlatform(),
                     m_lastServerOverride,
                     [self](const Registration &, const QString &error) {
                         if (self)
                             self->settle(error);
                     });
}

void OnboardingViewModel::retry()
{
    if (!m_lastCode.isEmpty())
        redeemCode(m_lastName, m_lastCode, m_lastServerOverride);
}

void OnboardingViewModel::connectGoogleDrive()
{
    if (m_backupInFlight)
        return;

    const QString scopeId = !m_service.homeScopeId().isEmpty()
        ? m_service.homeScopeId()
        : m_service.deviceId();

    if (!m_driveConnect) {
        m_service.setBackupDecision(QStringLiteral("connected"));
        m_backupStatusMessage.clear();
        emit backupStatusMessageChanged();
        if (m_needsBackupDecision) {
            m_needsBackupDecision = false;
            emit needsBackupDecisionChanged();
        }
        return;
    }

    m_backupInFlight = true;
    m_backupStatusMessage.clear();
    emit backupInFlightChanged();
    emit backupStatusMessageChanged();

    QPointer<OnboardingViewModel> self(this);
    m_driveConnect(scopeId, [self](bool ok, const QString &message) {
        if (!self)
            return;
        self->m_backupInFlight = false;
        emit self->backupInFlightChanged();
        if (ok) {
            self->m_service.setBackupDecision(QStringLiteral("connected"));
            self->m_backupStatusMessage.clear();
            emit self->backupStatusMessageChanged();
            if (self->m_needsBackupDecision) {
                self->m_needsBackupDecision = false;
                emit self->needsBackupDecisionChanged();
            }
            return;
        }
        self->m_backupStatusMessage = message.trimmed().isEmpty()
            ? QStringLiteral("Google Drive sign-in did not complete. Try again or choose Not now.")
            : message.trimmed();
        emit self->backupStatusMessageChanged();
    });
}

void OnboardingViewModel::declineGoogleDrive()
{
    const QString scopeId = !m_service.homeScopeId().isEmpty()
        ? m_service.homeScopeId()
        : m_service.deviceId();
    if (m_driveDecline)
        m_driveDecline(scopeId);
    m_service.setBackupDecision(QStringLiteral("declined"));
    m_backupStatusMessage =
        QStringLiteral("No offsite copy. Your photos, videos, and voice notes stay on this device.");
    emit backupStatusMessageChanged();
    if (m_needsBackupDecision) {
        m_needsBackupDecision = false;
        emit needsBackupDecisionChanged();
    }
}

AssetReplyRouter &OnboardingViewModel::adminRouter()
{
    if (!m_adminRouter) {
        m_adminRouter = std::make_unique<AssetReplyRouter>(m_service.channel().transport());
        m_adminRouter->setDeviceIdProvider([this]() { return m_service.deviceId(); });
    }
    return *m_adminRouter;
}

QString OnboardingViewModel::resolvedAdminBaseUrl() const
{
    const QString channelUrl = m_service.channel().baseUrl().trimmed();
    if (!channelUrl.isEmpty())
        return channelUrl;
    const AppConfig cfg = AppConfig::fromEnvironment();
    return m_service.effectiveServerUrl(!cfg.url.isEmpty() ? cfg.url : cfg.travelSyncUrl);
}

void OnboardingViewModel::mintInvite(const QString &name, const QString &email,
                                     const QStringList &grantedScopes, bool grantEditor)
{
    if (m_inviteInFlight)
        return;

    const QString trimmedName = name.trimmed();
    QString effectiveEmail = email.trimmed();
    if (trimmedName.isEmpty() && effectiveEmail.isEmpty()) {
        m_errorMessage = QStringLiteral("Enter the traveler's name before creating an invite.");
        emit errorMessageChanged();
        return;
    }
    if (effectiveEmail.isEmpty()) {
        const QString suffix = QUuid::createUuid().toString(QUuid::Id128).left(8);
        effectiveEmail = slugifyTravelerName(trimmedName) + QLatin1Char('-') + suffix
            + QStringLiteral("@invite.tripplanner.local");
    }

    const QString bearer = m_service.authToken();
    const QString base = resolvedAdminBaseUrl();
    if (bearer.isEmpty() || base.isEmpty()) {
        m_errorMessage = QStringLiteral("Sign in with an invite code before creating invites.");
        emit errorMessageChanged();
        return;
    }

    QStringList cleanScopes;
    for (const QString &s : grantedScopes) {
        const QString id = s.trimmed();
        if (!id.isEmpty() && !cleanScopes.contains(id))
            cleanScopes.append(id);
    }

    QJsonObject body;
    if (!trimmedName.isEmpty())
        body.insert(QStringLiteral("name"), trimmedName);
    body.insert(QStringLiteral("email"), effectiveEmail);
    body.insert(QStringLiteral("auto_home_scope"), true);
    if (!trimmedName.isEmpty())
        body.insert(QStringLiteral("home_scope_label"), trimmedName);
    body.insert(QStringLiteral("granted_scopes"), QJsonArray::fromStringList(cleanScopes));
    body.insert(QStringLiteral("grant_editor"), grantEditor);

    m_inviteInFlight = true;
    m_errorMessage.clear();
    emit inviteInFlightChanged();
    emit errorMessageChanged();

    QUrl url(base);
    url.setPath(QStringLiteral("/api/tp/invite"));
    const QString who = !trimmedName.isEmpty() ? trimmedName : effectiveEmail;
    const QString scopesSummary = cleanScopes.isEmpty()
        ? QStringLiteral("Personal space")
        : cleanScopes.join(QStringLiteral(", "));

    QPointer<OnboardingViewModel> self(this);
    adminRouter().post(url, bearer, QJsonDocument(body).toJson(QJsonDocument::Compact),
                       [self, who, scopesSummary](const ArtworkReply &reply) {
                           if (!self)
                               return;
                           self->m_inviteInFlight = false;
                           emit self->inviteInFlightChanged();
                           if (reply.status != 200) {
                               self->m_errorMessage = errorMessageFromReply(
                                   reply, QStringLiteral("Could not create invite code."));
                               emit self->errorMessageChanged();
                               return;
                           }
                           const QJsonObject obj = QJsonDocument::fromJson(reply.body).object();
                           const QString code = obj.value(QStringLiteral("code")).toString().trimmed();
                           if (code.isEmpty()) {
                               self->m_errorMessage = QStringLiteral("Server returned no invite code.");
                               emit self->errorMessageChanged();
                               return;
                           }
                           self->m_lastMintedCode = code;
                           self->m_lastInviteGrantSummary =
                               QStringLiteral("This code sets up %1. %1 will see: %2. Nothing else.")
                                   .arg(who, scopesSummary);
                           emit self->inviteMintedChanged();
                       });
}

void OnboardingViewModel::listDevices()
{
    if (m_devicesInFlight)
        return;

    const QString bearer = m_service.authToken();
    const QString base = resolvedAdminBaseUrl();
    if (bearer.isEmpty() || base.isEmpty())
        return;

    m_devicesInFlight = true;
    emit devicesInFlightChanged();

    QUrl url(base);
    url.setPath(QStringLiteral("/api/collections/devices/records"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("100"));
    url.setQuery(query);

    QPointer<OnboardingViewModel> self(this);
    adminRouter().get(url, bearer, [self](const ArtworkReply &reply) {
        if (!self)
            return;
        self->m_devicesInFlight = false;
        emit self->devicesInFlightChanged();
        if (reply.status < 200 || reply.status >= 300) {
            self->m_errorMessage = errorMessageFromReply(
                reply, QStringLiteral("Could not load registered devices."));
            emit self->errorMessageChanged();
            return;
        }
        const QJsonArray items = QJsonDocument::fromJson(reply.body).object()
                                     .value(QStringLiteral("items")).toArray();
        const QString myDevice = self->m_service.deviceId();
        QVariantList list;
        for (const QJsonValue &val : items) {
            const QJsonObject obj = val.toObject();
            const QString id = obj.value(QStringLiteral("id")).toString().trimmed();
            if (id.isEmpty())
                continue;
            const QString revokedOn = obj.value(QStringLiteral("revoked_on")).toString().trimmed();
            QVariantMap entry;
            entry.insert(QStringLiteral("id"), id);
            entry.insert(QStringLiteral("label"), obj.value(QStringLiteral("label")).toString());
            entry.insert(QStringLiteral("platform"), obj.value(QStringLiteral("platform")).toString());
            entry.insert(QStringLiteral("created"), obj.value(QStringLiteral("created")).toString());
            entry.insert(QStringLiteral("revoked_on"), revokedOn);
            entry.insert(QStringLiteral("revoked"), !revokedOn.isEmpty());
            entry.insert(QStringLiteral("isCurrent"), id == myDevice);
            list.append(entry);
        }
        self->m_registeredDevices = list;
        emit self->registeredDevicesChanged();
    });
}

void OnboardingViewModel::revokeDevice(const QString &deviceId)
{
    const QString targetId = deviceId.trimmed();
    if (targetId.isEmpty())
        return;

    const QString bearer = m_service.authToken();
    const QString base = resolvedAdminBaseUrl();
    if (bearer.isEmpty() || base.isEmpty()) {
        m_errorMessage = QStringLiteral("Sign in before revoking a device.");
        emit errorMessageChanged();
        return;
    }

    QUrl recordUrl(base);
    recordUrl.setPath(QStringLiteral("/api/collections/devices/records/") + targetId);

    QJsonObject patchBody;
    patchBody.insert(QStringLiteral("revoked_on"),
                     QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs));

    QPointer<OnboardingViewModel> self(this);
    adminRouter().patch(
        recordUrl, bearer, QJsonDocument(patchBody).toJson(QJsonDocument::Compact),
        [self, recordUrl, bearer, targetId](const ArtworkReply &patchReply) {
            if (!self)
                return;
            const bool patchOk = (patchReply.status >= 200 && patchReply.status < 300);
            self->adminRouter().destroy(
                recordUrl, bearer,
                [self, targetId, patchOk](const ArtworkReply &delReply) {
                    if (!self)
                        return;
                    const bool delOk = (delReply.status >= 200 && delReply.status < 300)
                        || delReply.status == 404;
                    if (!patchOk && !delOk) {
                        self->m_errorMessage = errorMessageFromReply(
                            delReply, QStringLiteral("Could not revoke device."));
                        emit self->errorMessageChanged();
                        return;
                    }
                    QVariantList kept;
                    for (const QVariant &item : self->m_registeredDevices) {
                        const QVariantMap map = item.toMap();
                        if (map.value(QStringLiteral("id")).toString() != targetId)
                            kept.append(map);
                    }
                    self->m_registeredDevices = kept;
                    emit self->registeredDevicesChanged();
                });
        });
}

QString OnboardingViewModel::inviteFromArguments(const QStringList &args)
{
    const QStringList effectiveArgs = args.isEmpty() ? QCoreApplication::arguments() : args;
    return InviteCode::fromArguments(effectiveArgs).text();
}

bool OnboardingViewModel::processHeadlessBootstrap(const QString &cliCode)
{
    QString code = InviteCode::normalize(cliCode).text();
    if (code.isEmpty())
        code = inviteFromArguments();
    if (code.isEmpty())
        code = InviteCode::fromEnvironment().text();
    if (code.isEmpty())
        return false;
    redeemCode(code);
    return true;
}

void OnboardingViewModel::settle(const QString &error)
{
    m_inFlight = false;
    emit inFlightChanged();
    if (error.isEmpty())
        handleRegistrationSuccess();
    else
        handleRegistrationFailure(error);
}

void OnboardingViewModel::handleRegistrationSuccess()
{
    m_errorMessage.clear();
    emit errorMessageChanged();
    const bool needsBackup = m_service.needsBackupDecision();
    if (m_needsBackupDecision != needsBackup) {
        m_needsBackupDecision = needsBackup;
        emit needsBackupDecisionChanged();
    }
    m_isOnboarded = true;
    emit isOnboardedChanged();
    emit currentTravelerChanged();
    NotificationPermission::ensureNotificationPermission();
    emit registrationSucceeded();
}

void OnboardingViewModel::handleRegistrationFailure(const QString &error)
{
    m_errorMessage = translateError(error);
    emit errorMessageChanged();
}

QString OnboardingViewModel::detectPlatform()
{
#if defined(Q_OS_ANDROID)
    return QStringLiteral("android");
#elif defined(Q_OS_WIN)
    return QStringLiteral("desktop");
#else
    return QStringLiteral("other");
#endif
}
