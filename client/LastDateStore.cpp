#include "LastDateStore.h"

#include <QSettings>

namespace {

const char *const kLastDateKey = "last_date";

} // namespace

namespace LastDateStore {

void save(const QDate &date)
{
    if (!date.isValid())
        return;
    QSettings settings;
    settings.setValue(QLatin1String(kLastDateKey), date.toString(Qt::ISODate));
}

QDate load()
{
    QSettings settings;
    const QString lastDateStr = settings.value(QLatin1String(kLastDateKey)).toString();
    if (lastDateStr.isEmpty())
        return {};
    return QDate::fromString(lastDateStr, Qt::ISODate);
}

} // namespace LastDateStore
