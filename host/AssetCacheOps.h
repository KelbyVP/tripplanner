#pragma once

#include <QString>

struct AssetCacheOps {
    QString (*load)(const QString &root, const QString &key);
    void (*store)(const QString &root, const QString &key, const QString &value);
};
using CacheRef = AssetCacheOps;
