#include "HeroSourceResolver.h"

#include <QFile>
#include <QUrl>

namespace {

QString localPathFromCacheUrl(const QString &url)
{
    if (url.isEmpty())
        return {};
    if (url.startsWith(QLatin1String("http:")) || url.startsWith(QLatin1String("https:")))
        return {};
    if (!url.startsWith(QLatin1String("file:")))
        return url;
    const QString fromUrl = QUrl(url).toLocalFile();
    if (!fromUrl.isEmpty())
        return fromUrl;
    QString stripped = url;
    if (stripped.startsWith(QLatin1String("file:///")))
        stripped = stripped.mid(8);
    else if (stripped.startsWith(QLatin1String("file://")))
        stripped = stripped.mid(7);
    return stripped;
}

} // namespace

namespace HeroSourceResolver {

QString resolve(const QString &path)
{
    return QUrl::fromLocalFile(path).toString();
}

QString usableCacheFileUrl(const QString &url)
{
    const QString path = localPathFromCacheUrl(url);
    if (path.isEmpty() || !QFile::exists(path))
        return {};
    if (url.startsWith(QLatin1String("file:")))
        return resolve(path);
    return resolve(path);
}

} // namespace HeroSourceResolver
