#pragma once

#include "DayIdentity.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QString>
#include <QUrl>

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

struct AssetCacheOps {
    QString (*load)(const QString &root, const QString &key);
    void (*store)(const QString &root, const QString &key, const QString &value);
};
using CacheRef = AssetCacheOps;

/// The read-only calendar half of a descriptor (Brief 10 K2). Artwork and
/// caption leave every slot null, so AssetChannel's identity path is inert for
/// them; day identity fills them all in. One channel class, N descriptors: the
/// endpoint shapes, the trip pick, the projection, and the store all arrive as
/// values, never as a subclass.
struct AssetIdentityOps {
    QUrl (*tripByIdUrl)(const QUrl &base, const QString &tripId);
    QUrl (*tripListUrl)(const QUrl &base);
    QUrl (*listUrl)(const QUrl &base, const QString &parentId, int page);
    /// K9 steps 2 and 3. An empty object means "do not guess".
    QJsonObject (*pickTrip)(const QJsonArray &items, const QString &reservation);
    DayIdentitySnapshot (*projectAll)(const QJsonObject &tripJson,
                                      const QJsonArray &items, const QDate &liveDate);
    bool (*cacheRead)(const QString &root, DayIdentitySnapshot *out);
    bool (*cacheWrite)(const QString &root, const DayIdentitySnapshot &snapshot);
};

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
};

extern const AssetDescriptor kArtworkDescriptor;
extern const AssetDescriptor kCaptionDescriptor;
