#include "OnboardingViewModel.h"
#include "DeviceRegisterChannel.h"

#include <QCoreApplication>
#include <QSettings>

#include <QStringList>

#include "FixtureRepository.h"
#include <QVariantMap>

namespace {

QString normalized(const QString &raw)
{
    const QString trimmed = raw.trimmed().toLower();
    QString result;
    bool inSeparator = false;
    for (const QChar ch : trimmed) {
        if (ch.isLetterOrNumber()) {
            result.append(ch);
            inSeparator = false;
        } else if (ch.isSpace() || ch == QLatin1Char('-') || ch == QLatin1Char(',') || ch == QLatin1Char('.') || ch == QLatin1Char('_') || ch == QLatin1Char('/') || ch == QLatin1Char('\\') || ch == QChar(0x00B7)) {
            // Convert any whitespace, commas, dots, slashes, middle dots, or hyphens into a single hyphen delimiter
            if (!result.isEmpty() && !inSeparator) {
                result.append(QLatin1Char('-'));
                inSeparator = true;
            }
        }
        // Other stray characters (e.g. quotes, brackets) are discarded
    }
    // Trim trailing hyphen if any
    while (result.endsWith(QLatin1Char('-')))
        result.chop(1);
    return result;
}

QString envCode()
{
    return QString::fromLocal8Bit(qgetenv("TP_INVITE_CODE")).trimmed();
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

#include "IAssetTransport.h"

class NullAssetTransport : public IAssetTransport
{
public:
    QString get(const QUrl &, const QString &) override { return {}; }
    QString post(const QUrl &, const QString &, const QByteArray &) override {
        return {};
    }
    QString patch(const QUrl &, const QString &, const QByteArray &) override { return {}; }
    AssetTransportSignals *transportSignals() const override {
        return const_cast<AssetTransportSignals *>(&m_signals);
    }
private:
    AssetTransportSignals m_signals;
};

} // namespace

OnboardingViewModel *OnboardingViewModel::instance()
{
    static NullAssetTransport nullTransport;
    static DeviceRegisterChannel registerChannel(nullTransport);
    static OnboardingViewModel vm(registerChannel);
    return &vm;
}

OnboardingViewModel *OnboardingViewModel::create(QQmlEngine *, QJSEngine *)
{
    return instance();
}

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

QString OnboardingViewModel::currentTraveler() const
{
    QSettings settings;
    return settings.value(QStringLiteral("display_name")).toString();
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
    return normalized(raw);
}

void OnboardingViewModel::redeemCode(const QString &code)
{
    if (m_inFlight || m_channel.inFlight())
        return;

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

QString OnboardingViewModel::inviteFromArguments(const QStringList &args)
{
    const QStringList effectiveArgs = args.isEmpty() ? QCoreApplication::arguments() : args;
    for (int i = 0; i < effectiveArgs.size(); ++i) {
        if (effectiveArgs.at(i) == QLatin1String("--invite")) {
            if (i + 1 < effectiveArgs.size())
                return effectiveArgs.at(i + 1).trimmed();
            return QString();
        }
    }
    return QString();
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
