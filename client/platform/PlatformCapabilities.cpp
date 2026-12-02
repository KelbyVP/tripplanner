#include "platform/PlatformCapabilities.h"
#include "ui/QmlSingleton.h"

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
    : ICapabilities(parent)
    , m_now(capabilityDefaultsFor(platformName()))
{
}

PlatformCapabilities *PlatformCapabilities::instance()
{
    static PlatformCapabilities *const caps = new PlatformCapabilities(nullptr);
    return caps;
}

PlatformCapabilities *PlatformCapabilities::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<PlatformCapabilities>(engine, [] { return PlatformCapabilities::instance(); });
}

QString PlatformCapabilities::platformName()
{
    return QSysInfo::productType();
}
