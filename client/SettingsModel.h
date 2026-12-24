#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVariantList>

#include "SkinCategoryMap.h"

/// The settings control for the §2.7 skin-category map, automatic theme
/// proposal toggle, device & media storage management, and trip invite minting,
/// exposed to QML as the singleton `Settings`.
class SettingsModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Settings)
    QML_SINGLETON

    Q_PROPERTY(QString mapTitle READ mapTitle CONSTANT)
    Q_PROPERTY(QString backLabel READ backLabel CONSTANT)
    Q_PROPERTY(QString resetLabel READ resetLabel CONSTANT)
    Q_PROPERTY(QString noneLabel READ noneLabel CONSTANT)
    Q_PROPERTY(QVariantList categories READ categories NOTIFY categoriesChanged)
    Q_PROPERTY(QVariantList skinChoices READ skinChoices CONSTANT)
    Q_PROPERTY(QString sunDayAtplaceLabel READ sunDayAtplaceLabel CONSTANT)
    Q_PROPERTY(QString sunDayIntransitLabel READ sunDayIntransitLabel CONSTANT)
    Q_PROPERTY(QString brightDayIntransitLabel READ brightDayIntransitLabel CONSTANT)
    Q_PROPERTY(QString indoorDayDuskLabel READ indoorDayDuskLabel CONSTANT)
    Q_PROPERTY(QString indoorNightIntransitLabel READ indoorNightIntransitLabel CONSTANT)
    Q_PROPERTY(QString darkNightAtplaceLabel READ darkNightAtplaceLabel CONSTANT)
    Q_PROPERTY(QString darkNightIntransitLabel READ darkNightIntransitLabel CONSTANT)
    Q_PROPERTY(QString leavebySunLabel READ leavebySunLabel CONSTANT)

    // Automatic skin proposals toggle (§2.7).
    Q_PROPERTY(bool autoSkinProposals READ autoSkinProposals WRITE setAutoSkinProposals NOTIFY autoSkinProposalsChanged)
    Q_PROPERTY(QString autoProposalTitle READ autoProposalTitle CONSTANT)
    Q_PROPERTY(QString autoProposalOnLabel READ autoProposalOnLabel CONSTANT)
    Q_PROPERTY(QString autoProposalOffLabel READ autoProposalOffLabel CONSTANT)

    // Device management & photo/video/audio storage breakdown.
    Q_PROPERTY(QString devicesTitle READ devicesTitle CONSTANT)
    Q_PROPERTY(QString storageSummaryLine READ storageSummaryLine NOTIFY storageChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(QString currentDeviceBadge READ currentDeviceBadge CONSTANT)
    Q_PROPERTY(QString revokeDeviceLabel READ revokeDeviceLabel CONSTANT)
    Q_PROPERTY(QString revokedDeviceBadge READ revokedDeviceBadge CONSTANT)

    // Trip invite minting.
    Q_PROPERTY(QString inviteTitle READ inviteTitle CONSTANT)
    Q_PROPERTY(QVariantList inviteScopes READ inviteScopes CONSTANT)
    Q_PROPERTY(QString selectedInviteScope READ selectedInviteScope WRITE setSelectedInviteScope NOTIFY inviteChanged)
    Q_PROPERTY(QString mintInviteLabel READ mintInviteLabel CONSTANT)
    Q_PROPERTY(QString mintedInviteCode READ mintedInviteCode NOTIFY inviteChanged)
    Q_PROPERTY(QString mintedInviteMeta READ mintedInviteMeta NOTIFY inviteChanged)

public:
    // No default argument: Qt would pick it over create() for the singleton.
    explicit SettingsModel(QObject *parent);

    static SettingsModel *instance();
    static SettingsModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    void setStoreRoot(const QString &storeRoot);

    QString mapTitle() const { return QStringLiteral("Theme map"); }
    QString backLabel() const { return QStringLiteral("Back"); }
    QString resetLabel() const { return QStringLiteral("Reset map"); }
    QString noneLabel() const { return QStringLiteral("None"); }

    QString sunDayAtplaceLabel() const { return labelFor(QStringLiteral("sun_day_atplace")); }
    QString sunDayIntransitLabel() const { return labelFor(QStringLiteral("sun_day_intransit")); }
    QString brightDayIntransitLabel() const { return labelFor(QStringLiteral("bright_day_intransit")); }
    QString indoorDayDuskLabel() const { return labelFor(QStringLiteral("indoor_day_dusk_any")); }
    QString indoorNightIntransitLabel() const { return labelFor(QStringLiteral("indoor_night_intransit")); }
    QString darkNightAtplaceLabel() const { return labelFor(QStringLiteral("dark_night_atplace")); }
    QString darkNightIntransitLabel() const { return labelFor(QStringLiteral("dark_night_intransit")); }
    QString leavebySunLabel() const { return labelFor(QStringLiteral("leaveby_sun")); }

    bool autoSkinProposals() const { return m_autoProposals; }
    void setAutoSkinProposals(bool enabled);
    QString autoProposalTitle() const { return QStringLiteral("Automatic theme proposals"); }
    QString autoProposalOnLabel() const { return QStringLiteral("Enabled"); }
    QString autoProposalOffLabel() const { return QStringLiteral("Off"); }

    QString devicesTitle() const { return QStringLiteral("Devices & storage"); }
    QString storageSummaryLine() const;
    QVariantList devices() const { return m_devices; }
    QString currentDeviceBadge() const { return QStringLiteral("This device"); }
    QString revokeDeviceLabel() const { return QStringLiteral("Revoke"); }
    QString revokedDeviceBadge() const { return QStringLiteral("Revoked"); }

    QString inviteTitle() const { return QStringLiteral("Trip invites"); }
    QVariantList inviteScopes() const;
    QString selectedInviteScope() const { return m_selectedInviteScope; }
    void setSelectedInviteScope(const QString &scope);
    QString mintInviteLabel() const { return QStringLiteral("Mint invite code"); }
    QString mintedInviteCode() const { return m_mintedInviteCode; }
    QString mintedInviteMeta() const { return m_mintedInviteMeta; }

    QVariantList categories() const;
    QVariantList skinChoices() const;

    Q_INVOKABLE void setCategorySkin(const QString &categoryId, const QString &skinId);
    Q_INVOKABLE void resetMap();
    Q_INVOKABLE QString evaluateAutoSkin(const QString &light,
                                         const QString &time,
                                         const QString &place,
                                         bool leaveByOpen) const;

    Q_INVOKABLE void refreshStorage();
    void setStorageBytesOverride(qint64 photoBytes, qint64 videoBytes, qint64 audioBytes);
    Q_INVOKABLE void registerDevice(const QString &id, const QString &name,
                                    const QString &platform, bool current = false);
    Q_INVOKABLE bool revokeDevice(const QString &deviceId);

    Q_INVOKABLE QString mintInvite();

    /// A settings preview of the leave-by band (ok, warn, alert).
    using LeaveByDemoHook = void (*)(const QString &state);
    static void setLeaveByDemoHook(LeaveByDemoHook hook);
    Q_INVOKABLE void previewLeaveByDemo(const QString &state);

    using InviteMintHook = QString (*)(const QString &scope);
    static void setInviteMintHook(InviteMintHook hook);

signals:
    void categoriesChanged();
    void autoSkinProposalsChanged();
    void storageChanged();
    void devicesChanged();
    void inviteChanged();
    void deviceRevoked(const QString &deviceId);
    void inviteMinted(const QString &code, const QString &scope);

private:
    QString labelFor(const QString &categoryId) const;
    void loadSettingsState();
    void saveSettingsState() const;

    QString m_storeRoot;
    SkinCategoryMap m_map;
    bool m_autoProposals{true};
    QVariantList m_devices;
    bool m_hasStorageOverride{false};
    qint64 m_photoBytes{0};
    qint64 m_videoBytes{0};
    qint64 m_audioBytes{0};
    QString m_selectedInviteScope{QStringLiteral("trip")};
    QString m_mintedInviteCode;
    QString m_mintedInviteMeta;
};
