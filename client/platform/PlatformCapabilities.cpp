#include "platform/PlatformCapabilities.h"

#include <QSysInfo>

PlatformDefaults capabilityDefaultsFor(const QString &osName)
{
    PlatformDefaults defaults;
    if (osName.compare(QLatin1String("android"), Qt::CaseInsensitive) == 0) {
        // app-spec 3.3 and 3.4: capture is primary input, no keyboard is
        // assumed, and the shell fills the display.
        defaults.hasCamera = true;
        defaults.hasKeyboard = false;
        defaults.ownsWholeScreen = true;
        return defaults;
    }
    // Windows, and anything that is not the phone shell. Import only, full
    // shortcut set, windowed. Failing this way round is deliberate: an unknown
    // platform must not acquire a capture control the project never built.
    defaults.hasCamera = false;
    defaults.hasKeyboard = true;
    defaults.ownsWholeScreen = false;
    return defaults;
}

PlatformCapabilities::PlatformCapabilities(QObject *parent)
    : QObject(parent)
    , m_now(capabilityDefaultsFor(platformName()))
{
}

PlatformCapabilities *PlatformCapabilities::instance()
{
    static PlatformCapabilities *const caps = new PlatformCapabilities(nullptr);
    return caps;
}

PlatformCapabilities *PlatformCapabilities::create(QQmlEngine *, QJSEngine *)
{
    PlatformCapabilities *caps = instance();
    QQmlEngine::setObjectOwnership(caps, QQmlEngine::CppOwnership);
    return caps;
}

QString PlatformCapabilities::platformName()
{
    return QSysInfo::productType();
}

void PlatformCapabilities::setHasCameraForTest(bool value)
{
    if (m_now.hasCamera == value)
        return;
    m_now.hasCamera = value;
    emit capabilitiesChanged();
}

void PlatformCapabilities::setHasKeyboardForTest(bool value)
{
    if (m_now.hasKeyboard == value)
        return;
    m_now.hasKeyboard = value;
    emit capabilitiesChanged();
}

void PlatformCapabilities::setOwnsWholeScreenForTest(bool value)
{
    if (m_now.ownsWholeScreen == value)
        return;
    m_now.ownsWholeScreen = value;
    emit capabilitiesChanged();
}

void PlatformCapabilities::resetForTest()
{
    const PlatformDefaults defaults = capabilityDefaultsFor(platformName());
    if (m_now.hasCamera == defaults.hasCamera
        && m_now.hasKeyboard == defaults.hasKeyboard
        && m_now.ownsWholeScreen == defaults.ownsWholeScreen) {
        return;
    }
    m_now = defaults;
    emit capabilitiesChanged();
}
