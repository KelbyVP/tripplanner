#include "OnboardingViewModel.h"
#include "DeviceRegisterChannel.h"

#include <QCoreApplication>
#include <QSettings>

#include <QStringList>

namespace {

QString normalized(const QString &raw)
{
    const QString trimmed = raw.trimmed().toLower();
    QString result;
    bool inSpace = false;
    for (const QChar ch : trimmed) {
        if (ch.isSpace()) {
            if (!inSpace) {
                result.append(QLatin1Char('-'));
                inSpace = true;
            }
        } else {
            result.append(ch);
            inSpace = false;
        }
    }
    return result;
}

QString envCode()
{
    return QString::fromLocal8Bit(qgetenv("TP_INVITE_CODE")).trimmed();
}

QString inviteFromArguments()
{
    const QStringList args = QCoreApplication::arguments();
    for (int i = 0; i < args.size() - 1; ++i) {
        if (args.at(i) == QLatin1String("--invite"))
            return args.at(i + 1).trimmed();
    }
    return {};
}

bool hasWordUsed(const QString &error)
{
    const QString lower = error.toLower();
    const QStringList words = lower.split(QLatin1Char(' '), Qt::SkipEmptyParts);
    for (const QString &w : words) {
        if (w == QLatin1String("used") || w.startsWith(QLatin1String("used,")) || w.startsWith(QLatin1String("used.")))
            return true;
    }
    return false;
}

// Maps a DeviceRegisterChannel error to the app-spec §3.5 copy contract.
QString translateError(const QString &error)
{
    const QString e = error.trimmed();
    if (e.compare(QLatin1String("no invite code provided"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("Enter all 4 words of your invite code.");
    if (e.contains(QLatin1String("redeem"), Qt::CaseInsensitive)
        || hasWordUsed(e))
        return QStringLiteral("That code was already used.");
    if (e.contains(QLatin1String("know"), Qt::CaseInsensitive)
        || e.contains(QLatin1String("carries that code"), Qt::CaseInsensitive)
        || e.contains(QLatin1String("invalid code"), Qt::CaseInsensitive))
        return QStringLiteral("We do not know that code. Check each word.");
    // Default: any other failure (network unreachable, timeout, no address,
    // empty server response) is an offline-style condition with a retry path.
    return QStringLiteral("No connection. Check Wi-Fi or cellular.");
}

bool settingsHaveCredentials()
{
    QSettings settings;
    const QString deviceId = settings.value(QStringLiteral("tp_device_id")).toString();
    const QString userId = settings.value(QStringLiteral("tp_user_id")).toString();
    return !deviceId.isEmpty() && !userId.isEmpty();
}

} // namespace

OnboardingViewModel::OnboardingViewModel(DeviceRegisterChannel &channel, QObject *parent)
    : QObject(parent)
    , m_channel(channel)
    , m_deviceLabel(QString::fromLocal8Bit(qgetenv("TP_DEVICE_LABEL")))
{
    m_isOnboarded = settingsHaveCredentials();
    m_watchTimer.setInterval(10);
    connect(&m_watchTimer, &QTimer::timeout, this, &OnboardingViewModel::pollCompletion);
}

bool OnboardingViewModel::isOnboarded() const
{
    return m_isOnboarded;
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
    return normalized(raw);
}

void OnboardingViewModel::redeemCode(const QString &code)
{
    const QString normalizedCode = normalized(code);
    if (normalizedCode.isEmpty()) {
        m_errorMessage = QStringLiteral("Enter all 4 words of your invite code.");
        emit errorMessageChanged();
        return;
    }

    m_lastCode = normalizedCode;
    m_errorMessage.clear();
    emit errorMessageChanged();

    m_channel.registerDevice(normalizedCode, m_deviceLabel, detectPlatform());
    startWatch();
}

void OnboardingViewModel::retry()
{
    if (!m_lastCode.isEmpty())
        redeemCode(m_lastCode);
}

bool OnboardingViewModel::processHeadlessBootstrap(const QString &cliCode)
{
    QString code = cliCode.trimmed();
    if (code.isEmpty())
        code = inviteFromArguments();
    if (code.isEmpty())
        code = envCode();
    if (code.isEmpty())
        return false;
    redeemCode(code);
    return true;
}

void OnboardingViewModel::startWatch()
{
    m_inFlight = true;
    emit inFlightChanged();
    if (!m_channel.inFlight()) {
        // Synchronous failure (no server address, empty code): settle now.
        pollCompletion();
        return;
    }
    if (!m_watchTimer.isActive())
        m_watchTimer.start();
}

void OnboardingViewModel::pollCompletion()
{
    if (m_channel.inFlight())
        return;
    m_watchTimer.stop();
    m_inFlight = false;
    emit inFlightChanged();

    const QString error = m_channel.lastError();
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
