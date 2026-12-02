#pragma once

#include <QString>

/// Turns a cache path into the file URL the hero paints.
/// usableCacheFileUrl's two branches both call resolve.
namespace HeroSourceResolver {

QString resolve(const QString &path);
QString usableCacheFileUrl(const QString &url);

} // namespace HeroSourceResolver
