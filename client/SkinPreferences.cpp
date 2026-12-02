#include "SkinPreferences.h"

#include "ISettingsStore.h"

const char *SkinPreferences::key()
{
    return "skin/id";
}

void SkinPreferences::save(const QString &skinId) const
{
    QSettingsStore settings;
    settings.setValue(QLatin1String(key()), skinId);
}

QString SkinPreferences::load() const
{
    QSettingsStore settings;
    return settings.value(QLatin1String(key())).toString();
}
