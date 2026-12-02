#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QVariantList>

#include "SkinCategoryMap.h"

/// The settings control for the §2.7 skin-category map, exposed to QML as the
/// singleton `Settings`.
///
/// One screen's worth of names: the title, the two buttons, the eight
/// category labels, the row of categories with their current choice, and the
/// five catalogue skins to choose among. Every string this screen paints
/// arrives from here — the screen holds no literal. Skin display names come
/// from SkinCatalogue and nowhere else; Plain is not a catalogue id and this
/// model never names one.
///
/// Writes go through SkinCategoryMap, which owns the device-local override
/// file. This model is not a proposer and does not touch SkinController: no
/// skin changes at runtime from here, the manual hold (§2.7 rule 2) and the
/// look-lock path are untouched, and row 8 stays a skin choice — it cannot
/// become a question.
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

public:
    // No default argument: Qt would pick it over create() for the singleton.
    explicit SettingsModel(QObject *parent);

    static SettingsModel *instance();
    static SettingsModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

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

    // One row per category the table has: stable id, label, the effective
    // skin id, and the catalogue display name to paint ("" when the row
    // currently proposes none).
    QVariantList categories() const;

    // The five catalogue skins, ids and display names from SkinCatalogue.
    QVariantList skinChoices() const;

    Q_INVOKABLE void setCategorySkin(const QString &categoryId, const QString &skinId);
    Q_INVOKABLE void resetMap();

    /// A settings preview of the leave-by band (ok, warn, alert). The client
    /// does not know Leave-by. AppServices registers the callback.
    using LeaveByDemoHook = void (*)(const QString &state);
    static void setLeaveByDemoHook(LeaveByDemoHook hook);
    Q_INVOKABLE void previewLeaveByDemo(const QString &state);

signals:
    void categoriesChanged();

private:
    QString labelFor(const QString &categoryId) const;

    SkinCategoryMap m_map;
};
