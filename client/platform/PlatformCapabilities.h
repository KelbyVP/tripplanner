#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QString>

/// TDD 01 6.4.4. What this device can do, named per capability.
///
/// `Theme.phoneChrome` was one operating-system read standing in for three
/// different questions - is this layout narrow, is there a camera, does the
/// shell own the whole screen - and gap S20 is exactly that conflation. Width
/// answers the first (LayoutService). These three answer the rest.
struct PlatformDefaults {
    bool hasCamera{false};
    bool hasKeyboard{true};
    bool ownsWholeScreen{false};
};

/// The platform table. Pure, so both answers are reachable from one machine.
/// The comparison is case-insensitive because QSysInfo::productType() is not
/// contractually lower-case.
PlatformDefaults capabilityDefaultsFor(const QString &osName);

/// The QML singleton `Platform`.
class PlatformCapabilities : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Platform)
    QML_SINGLETON

    /// app-spec 3.3. Capture is primary input on the phone and absent on
    /// Windows, which imports from folders instead.
    Q_PROPERTY(bool hasCamera READ hasCamera NOTIFY capabilitiesChanged)
    /// app-spec 3.4. The shortcut set is a Windows feature.
    Q_PROPERTY(bool hasKeyboard READ hasKeyboard NOTIFY capabilitiesChanged)
    /// Window management, not layout: the phone shell fills the display, and
    /// the desktop preview runs in a window.
    Q_PROPERTY(bool ownsWholeScreen READ ownsWholeScreen NOTIFY capabilitiesChanged)

public:
    // No default argument: Qt would pick it over create() for the singleton.
    explicit PlatformCapabilities(QObject *parent);

    static PlatformCapabilities *instance();
    static PlatformCapabilities *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    /// This machine's platform name, as the defaults table reads it.
    static QString platformName();

    bool hasCamera() const { return m_now.hasCamera; }
    bool hasKeyboard() const { return m_now.hasKeyboard; }
    bool ownsWholeScreen() const { return m_now.ownsWholeScreen; }

    /// Test seams. Production never calls these: the defaults are the answer.
    void setHasCameraForTest(bool value);
    void setHasKeyboardForTest(bool value);
    void setOwnsWholeScreenForTest(bool value);
    void resetForTest();

signals:
    void capabilitiesChanged();

private:
    PlatformDefaults m_now;
};
