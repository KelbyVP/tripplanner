#include "OnboardingViewModel.h"

#include "FixtureRepository.h"
#include "InviteCode.h"
#include "OnboardingService.h"

#include <QCoreApplication>
#include <QtEnvironmentVariables>
#include <QPointer>
#include <QSettings>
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
    if (e.contains(QLatin1String("redeem"), Qt::CaseInsensitive) || hasWordUsed(e))
        return QStringLiteral("That code was already used.");
    if (e.contains(QLatin1String("know"), Qt::CaseInsensitive)
        || e.contains(QLatin1String("carries that code"), Qt::CaseInsensitive)
        || e.contains(QLatin1String("invalid code"), Qt::CaseInsensitive))
        return QStringLiteral("We do not know that code. Check each word.");
    return QStringLiteral("No connection. Check Wi-Fi or cellular.");
}

} // namespace

OnboardingViewModel::OnboardingViewModel(OnboardingService &service, QObject *parent)
    : QObject(parent)
    , m_service(service)
    , m_deviceLabel(qEnvironmentVariable("TP_DEVICE_LABEL"))
{
    m_isOnboarded = m_service.hasCredentials();
}

bool OnboardingViewModel::isOnboarded() const
{
    return m_isOnboarded;
}

QString OnboardingViewModel::currentTraveler() const
{
    QSettings settings;
    return settings.value(QStringLiteral("display_name")).toString();
}

QString OnboardingViewModel::currentTravelerId() const
{
    QSettings settings;
    return settings.value(QStringLiteral("tp_traveler_key")).toString().trimmed().toLower();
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

    QSettings settings;
    settings.setValue(QStringLiteral("tp_user_id"), userId);
    settings.setValue(QStringLiteral("tp_device_id"), deviceId);
    settings.setValue(QStringLiteral("tp_traveler_key"), key);
    settings.setValue(QStringLiteral("display_name"), displayName);
    settings.setValue(QStringLiteral("tp_device_model"), deviceModel);
    settings.sync();

    FixtureRepository::instance()->setPackingTravelerId(planTravelerId);

    m_errorMessage.clear();
    emit errorMessageChanged();
    m_isOnboarded = true;
    emit isOnboardedChanged();
    emit currentTravelerChanged();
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
    if (m_inFlight)
        return;

    const QString normalizedCode = InviteCode::normalize(code).text();
    if (normalizedCode.isEmpty()) {
        m_errorMessage = QStringLiteral("Enter all 4 words of your invite code.");
        emit errorMessageChanged();
        return;
    }

    m_lastCode = normalizedCode;
    m_errorMessage.clear();
    emit errorMessageChanged();
    m_inFlight = true;
    emit inFlightChanged();

    QPointer<OnboardingViewModel> self(this);
    m_service.redeem(normalizedCode, m_deviceLabel, detectPlatform(),
                     [self](const Registration &, const QString &error) {
                         if (self)
                             self->settle(error);
                     });
}

void OnboardingViewModel::retry()
{
    if (!m_lastCode.isEmpty())
        redeemCode(m_lastCode);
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
    m_isOnboarded = true;
    emit isOnboardedChanged();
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
