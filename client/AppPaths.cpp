#include "AppPaths.h"

#include <QStandardPaths>

namespace {

bool g_resolved = false;
QString g_appData;
QString g_cache;
QString g_temp;

QString location(QStandardPaths::StandardLocation kind)
{
    return QStandardPaths::writableLocation(kind);
}

} // namespace

namespace AppPaths {

void resolve()
{
    g_appData = location(QStandardPaths::AppDataLocation);
    g_cache = location(QStandardPaths::CacheLocation);
    g_temp = location(QStandardPaths::TempLocation);
    g_resolved = true;
}

QString appData()
{
    if (g_resolved)
        return g_appData;
    return location(QStandardPaths::AppDataLocation);
}

QString cache()
{
    if (g_resolved)
        return g_cache;
    return location(QStandardPaths::CacheLocation);
}

QString temp()
{
    if (g_resolved)
        return g_temp;
    return location(QStandardPaths::TempLocation);
}

} // namespace AppPaths
