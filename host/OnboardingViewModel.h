#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVariantList>

class DeviceRegisterChannel;
class QQmlEngine;
class QJSEngine;

/// First-run state machine for the device onboarding overlay (Brief 24 PR 1).
///
/// Detects an already-registered device from persistent QSettings and bridges
/// the invite-code redemption to DeviceRegisterChannel, exposing the state to
/// QML via Qt properties and invokables. The channel is injected by reference
/// so a test can drive it with a fake transport. Because the channel's success
/// callback is fixed at its own construction, this view model polls the channel
/// for completion (inFlight settling) rather than relying on a push signal.
class OnboardingViewModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool isOnboarded READ isOnboarded NOTIFY isOnboardedChanged)
    Q_PROPERTY(bool inFlight READ inFlight NOTIFY inFlightChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(QString deviceLabel READ deviceLabel WRITE setDeviceLabel NOTIFY deviceLabelChanged)
    Q_PROPERTY(QString currentTraveler READ currentTraveler NOTIFY currentTravelerChanged)
    Q_PROPERTY(QVariantList availableTravelers READ availableTravelers CONSTANT)

public:
    explicit OnboardingViewModel(DeviceRegisterChannel &channel, QObject *parent = nullptr);

    static OnboardingViewModel *instance();
    static OnboardingViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    bool isOnboarded() const;
    bool inFlight() const;
    QString errorMessage() const;
    QString deviceLabel() const;
    void setDeviceLabel(const QString &label);
    QString currentTraveler() const;
    QVariantList availableTravelers() const;

    /// Normalizes the code (trim, spaces to hyphens, lowercase) and registers
    /// this device with the backend using a platform string strictly in
    /// {"android", "desktop", "other"}.
    Q_INVOKABLE void redeemCode(const QString &code);
    Q_INVOKABLE void retry();

    /// Direct offline onboarding: pairs device with one of the four travelers
    /// (kelby, jill, clint, dawnell) without requiring Tailscale or remote server.
    Q_INVOKABLE void selectTraveler(const QString &travelerKey);

    /// Headless bootstrap. Prefers a non-empty cliCode, else reads --invite
    /// from the process arguments, else TP_INVITE_CODE. Returns true when a
    /// redemption was started.
    bool processHeadlessBootstrap(const QString &cliCode = QString());

    /// Extracts --invite value from arguments list, or empty if not present / empty.
    static QString inviteFromArguments(const QStringList &args = QStringList());

    /// Pure normalization used by redeemCode; exposed for direct unit tests.
    static QString normalizeCode(const QString &raw);

signals:
    void isOnboardedChanged();
    void inFlightChanged();
    void errorMessageChanged();
    void deviceLabelChanged();
    void currentTravelerChanged();
    void registrationSucceeded();

private:
    void startWatch();
    void pollCompletion();
    void handleRegistrationSuccess();
    void handleRegistrationFailure(const QString &error);
    static QString detectPlatform();

    DeviceRegisterChannel &m_channel;
    QTimer m_watchTimer;
    QString m_lastCode;
    QString m_deviceLabel;
    QString m_errorMessage;
    bool m_isOnboarded{false};
    bool m_inFlight{false};
};
