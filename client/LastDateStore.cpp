#include "LastDateStore.h"

#include "ISettingsStore.h"

namespace {

const char *const kLastDateKey = "last_date";

} // namespace

namespace LastDateStore {

void save(const QDate &date)
{
    if (!date.isValid())
        return;
    QSettingsStore settings;
    settings.setValue(QLatin1String(kLastDateKey), date.toString(Qt::ISODate));
}

QDate load()
{
    QSettingsStore settings;
    const QString lastDateStr = settings.value(QLatin1String(kLastDateKey)).toString();
    if (lastDateStr.isEmpty())
        return {};
    return QDate::fromString(lastDateStr, Qt::ISODate);
}

} // namespace LastDateStore
