#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVariantList>

class PlatformCapabilities;

/// TDD 01 6.4.5, step 3.9. The QML singleton `Actions`.
///
/// It projects the kit action table against this device's keyboard capability
/// and is the ONE object that decides whether a chord may fire. `trigger()`
/// refuses a disabled or unknown id, so a `Shortcut` that somehow exists on a
/// device with no keyboard still does nothing.
///
/// TDD 6.4.5 words the gate as `Layout.hasKeyboard`. It reads `Platform` here
/// instead, because 6.4.4 of the same document draws the line the other way:
/// width decides structure, a capability decides features, and a keyboard is a
/// capability. Naming it twice would give one fact two owners.
class ActionRegistry : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Actions)
    QML_SINGLETON

    /// Every declared action, each carrying its own `enabled`.
    Q_PROPERTY(QVariantList actions READ actions NOTIFY actionsChanged)
    /// The subset a shortcut is created for. Empty with no keyboard.
    Q_PROPERTY(QVariantList enabledActions READ enabledActions NOTIFY actionsChanged)

public:
    /// The capability set is injected, so both halves of the keyboard rule are
    /// reachable from one machine.
    ActionRegistry(PlatformCapabilities *capabilities, QObject *parent);

    static ActionRegistry *instance();
    static ActionRegistry *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    QVariantList actions() const;
    QVariantList enabledActions() const;

    /// Fires the action, or refuses. Returns whether it fired.
    Q_INVOKABLE bool trigger(const QString &id);
    /// The app-spec destination a navigation action moves to, or "".
    Q_INVOKABLE QString destinationFor(const QString &id) const;

signals:
    void actionsChanged();
    void activated(const QString &id);

private:
    bool hasKeyboard() const;

    PlatformCapabilities *m_capabilities{nullptr};
};
