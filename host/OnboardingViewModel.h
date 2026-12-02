#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

class OnboardingService;
class QQmlEngine;
class QJSEngine;

/// First-run state for the onboarding overlay.
///
/// The service owns the register call and the stored ids. Completion is a
/// callback, so this type does not poll the channel.
class OnboardingViewModel : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool isOnboarded READ isOnboarded NOTIFY isOnboardedChanged)
    Q_PROPERTY(bool inFlight READ inFlight NOTIFY inFlightChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(QString deviceLabel READ deviceLabel WRITE setDeviceLabel NOTIFY deviceLabelChanged)
    Q_PROPERTY(QString currentTraveler READ currentTraveler NOTIFY currentTravelerChanged)
    Q_PROPERTY(QString currentTravelerId READ currentTravelerId NOTIFY currentTravelerChanged)
    Q_PROPERTY(QVariantList availableTravelers READ availableTravelers CONSTANT)

public:
    explicit OnboardingViewModel(OnboardingService &service, QObject *parent = nullptr);

    static OnboardingViewModel *instance();
    static OnboardingViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    bool isOnboarded() const;
    bool inFlight() const;
    QString errorMessage() const;
    QString deviceLabel() const;
    void setDeviceLabel(const QString &label);
    QString currentTraveler() const;
    QString currentTravelerId() const;
    QVariantList availableTravelers() const;

    /// Normalizes the code and registers this device. Platform is one of
    /// "android", "desktop", or "other".
    Q_INVOKABLE void redeemCode(const QString &code);
    Q_INVOKABLE void retry();

    /// Offline pairing with one of kelby, jill, clint, dawnell.
    Q_INVOKABLE void selectTraveler(const QString &travelerKey);

    /// Headless bootstrap. Prefers a non-empty cliCode, else --invite, else
    /// TP_INVITE_CODE. Returns true when a redemption was started.
    bool processHeadlessBootstrap(const QString &cliCode = QString());

    /// Extracts --invite from arguments, or empty when the flag is absent.
    static QString inviteFromArguments(const QStringList &args = QStringList());

    /// Pure normalization used by redeemCode.
    static QString normalizeCode(const QString &raw);

signals:
    void isOnboardedChanged();
    void inFlightChanged();
    void errorMessageChanged();
    void deviceLabelChanged();
    void currentTravelerChanged();
    void registrationSucceeded();

private:
    void settle(const QString &error);
    void handleRegistrationSuccess();
    void handleRegistrationFailure(const QString &error);
    static QString detectPlatform();

    OnboardingService &m_service;
    QString m_lastCode;
    QString m_deviceLabel;
    QString m_errorMessage;
    bool m_isOnboarded{false};
    bool m_inFlight{false};
};
