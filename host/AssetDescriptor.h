#pragma once

#include "AssetCacheOps.h"
#include "AssetGroupOps.h"
#include "AssetIdentityOps.h"
#include "AssetMemoriesOps.h"
#include "AssetOccasionOps.h"
#include "AssetPackOps.h"

#include <QDate>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QString>
#include <QUrl>

/// Records list for one collection. The descriptors share this path;
/// each one adds its own query.
inline QUrl recordsUrl(const QUrl &base, const QString &collection)
{
    QUrl url(base);
    url.setPath(QStringLiteral("/api/collections/") + collection
                + QStringLiteral("/records"));
    return url;
}

/// Used when a descriptor carries no refresh interval of its own.
constexpr int kDefaultOccasionRefreshMs = 60000;
constexpr int kDefaultGroupRefreshMs = 15000;

/// One request the channel will run.
struct AssetJob {
    enum class Kind { Primary, Prefetch, Occasion, RetryPending, PrefetchOccasionList };
    Kind kind{Kind::Primary};
    QDate date;
    QString portTitle;
    QString country;
    QString portName;
    QString occasionId;
    QString dayId;
    QString start;
    QString label;
    QString scope;
    QString subjectKey;
};

using FilterFn = QString (*)(const AssetJob &);
using KeyFn = QString (*)(const AssetJob &);
using ProjectFn = QString (*)(const QJsonObject &);

struct AssetDescriptor {
    QLatin1StringView name;
    QLatin1StringView collection;
    bool readOnly;
    bool binaryPayload;
    FilterFn filter;
    KeyFn subjectKey;
    ProjectFn project;
    CacheRef cache;
    int refreshMs;
    AssetIdentityOps identity;
    AssetOccasionOps occasions;
    AssetGroupOps group;
    AssetPackOps pack;
    AssetMemoriesOps memories;
};

extern const AssetDescriptor kArtworkDescriptor;
extern const AssetDescriptor kCaptionDescriptor;
