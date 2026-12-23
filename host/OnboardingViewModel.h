#pragma once

#include "AssetReplyRouter.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <functional>
#include <memory>

class OnboardingService;
class QQmlEngine;
class QJSEngine;

/// First-run state for the onboarding overlay, invite minting, and device management.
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
    Q_PROPERTY(QString pendingName READ pendingName WRITE setPendingName NOTIFY pendingNameChanged)
    Q_PROPERTY(QString serverUrl READ serverUrl WRITE setServerUrl NOTIFY serverUrlChanged)
    Q_PROPERTY(QString currentTraveler READ currentTraveler NOTIFY currentTravelerChanged)
    Q_PROPERTY(QString currentTravelerId READ currentTravelerId NOTIFY currentTravelerChanged)
    Q_PROPERTY(QVariantList availableTravelers READ availableTravelers CONSTANT)
    Q_PROPERTY(bool needsBackupDecision READ needsBackupDecision NOTIFY needsBackupDecisionChanged)
    Q_PROPERTY(bool backupInFlight READ backupInFlight NOTIFY backupInFlightChanged)
    Q_PROPERTY(QString backupStatusMessage READ backupStatusMessage NOTIFY backupStatusMessageChanged)
    Q_PROPERTY(QString lastMintedCode READ lastMintedCode NOTIFY inviteMintedChanged)
    Q_PROPERTY(QString lastInviteGrantSummary READ lastInviteGrantSummary NOTIFY inviteMintedChanged)
    Q_PROPERTY(bool inviteInFlight READ inviteInFlight NOTIFY inviteInFlightChanged)
    Q_PROPERTY(QVariantList registeredDevices READ registeredDevices NOTIFY registeredDevicesChanged)
    Q_PROPERTY(bool devicesInFlight READ devicesInFlight NOTIFY devicesInFlightChanged)

public:
    using DriveConnectFn = std::function<void(const QString &scopeId,
                                              std::function<void(bool ok, const QString &message)>)>;
    using DriveDeclineFn = std::function<void(const QString &scopeId)>;

    explicit OnboardingViewModel(OnboardingService &service, QObject *parent = nullptr);

    static OnboardingViewModel *instance();
    static OnboardingViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    bool isOnboarded() const;
    bool inFlight() const;
    QString errorMessage() const;
    QString deviceLabel() const;
    void setDeviceLabel(const QString &label);
    QString pendingName() const { return m_pendingName; }
    void setPendingName(const QString &name);
    QString serverUrl() const;
    void setServerUrl(const QString &url);
    QString currentTraveler() const;
    QString currentTravelerId() const;
    QVariantList availableTravelers() const;

    bool needsBackupDecision() const { return m_needsBackupDecision; }
    bool backupInFlight() const { return m_backupInFlight; }
    QString backupStatusMessage() const { return m_backupStatusMessage; }
    void setDriveBackupActions(DriveConnectFn connectFn, DriveDeclineFn declineFn);

    QString lastMintedCode() const { return m_lastMintedCode; }
    QString lastInviteGrantSummary() const { return m_lastInviteGrantSummary; }
    bool inviteInFlight() const { return m_inviteInFlight; }
    QVariantList registeredDevices() const { return m_registeredDevices; }
    bool devicesInFlight() const { return m_devicesInFlight; }

    /// Normalizes the code and registers this device. Platform is one of
    /// "android", "desktop", or "other".
    Q_INVOKABLE void redeemCode(const QString &code);
    Q_INVOKABLE void redeemCode(const QString &travelerName, const QString &code,
                                const QString &serverUrlOverride = QString());
    Q_INVOKABLE void retry();

    /// Secondary offline sample mode with a unique per-install device UUID.
    Q_INVOKABLE void exploreOfflineSampleTrip(const QString &travelerName = QString());

    /// Offline pairing with one of kelby, jill, clint, dawnell.
    Q_INVOKABLE void selectTraveler(const QString &travelerKey);

    /// Step 2 post-redemption Google Drive backup offer controls (app-spec 3.5).
    Q_INVOKABLE void connectGoogleDrive();
    Q_INVOKABLE void declineGoogleDrive();

    /// Invite minting & device management for Settings (app-spec 3.5).
    Q_INVOKABLE void mintInvite(const QString &name, const QString &email,
                                const QStringList &grantedScopes = QStringList(),
                                bool grantEditor = false);
    Q_INVOKABLE void listDevices();
    Q_INVOKABLE void revokeDevice(const QString &deviceId);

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
    void pendingNameChanged();
    void serverUrlChanged();
    void currentTravelerChanged();
    void needsBackupDecisionChanged();
    void backupInFlightChanged();
    void backupStatusMessageChanged();
    void inviteMintedChanged();
    void inviteInFlightChanged();
    void registeredDevicesChanged();
    void devicesInFlightChanged();
    void registrationSucceeded();

private:
    void settle(const QString &error);
    void handleRegistrationSuccess();
    void handleRegistrationFailure(const QString &error);
    AssetReplyRouter &adminRouter();
    QString resolvedAdminBaseUrl() const;
    static QString detectPlatform();

    OnboardingService &m_service;
    std::unique_ptr<AssetReplyRouter> m_adminRouter;
    DriveConnectFn m_driveConnect;
    DriveDeclineFn m_driveDecline;
    QString m_pendingName;
    QString m_lastName;
    QString m_lastCode;
    QString m_lastServerOverride;
    QString m_deviceLabel;
    QString m_errorMessage;
    QString m_backupStatusMessage;
    QString m_lastMintedCode;
    QString m_lastInviteGrantSummary;
    QVariantList m_registeredDevices;
    bool m_isOnboarded{false};
    bool m_inFlight{false};
    bool m_needsBackupDecision{false};
    bool m_backupInFlight{false};
    bool m_inviteInFlight{false};
    bool m_devicesInFlight{false};
};
