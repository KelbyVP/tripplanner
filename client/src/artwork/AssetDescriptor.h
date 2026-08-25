#pragma once

#include "DayIdentity.h"
#include "TripData.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QString>
#include <QUrl>
#include <QVector>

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

/// The read-only day-diary half of a descriptor (Brief 11 K2). Artwork,
/// caption and day identity leave every slot null, so AssetChannel's occasion
/// path is inert for them; the occasion descriptor fills them all in. Same
/// shape as AssetIdentityOps above and for the same reason: the endpoint, the
/// projection and the store arrive as VALUES, so a fourth asset type is a
/// descriptor and never an OccasionChannel class.
struct AssetOccasionOps {
    /// K8. Keyed by day id only - there is no by-date lookup to fall back to,
    /// because a date filter with no trip clause can select another trip's day.
    QUrl (*listUrl)(const QUrl &base, const QString &dayId);
    /// Pure, and the same function the fixture path would use (K10 - K12). The
    /// third argument is the day's `all_aboard`, the K10 discriminator between
    /// the two `transit` rows a port day carries; it is not defaulted, so a new
    /// call site cannot drop the red row without failing to compile.
    QVector<Occasion> (*map)(const QJsonArray &items, const QString &dayId,
                             const QString &allAboard);
    /// K16 interim store: raw server items keyed by yyyy-MM-dd, remapped on
    /// every load. A hit carrying an empty array is an answered empty day, not
    /// a miss, so cacheRead reports the hit through its return value.
    ///
    /// The day id is part of the read, not only of the write: an entry filed
    /// under this date but recorded against another day is not this day's
    /// last-good, and serving it would paint one day's rows under another.
    bool (*cacheRead)(const QString &root, const QString &dateKey, const QString &dayId,
                      QJsonArray *out);
    bool (*cacheWrite)(const QString &root, const QString &dateKey,
                       const QString &dayId, const QJsonArray &items);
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
    AssetOccasionOps occasions;
};

extern const AssetDescriptor kArtworkDescriptor;
extern const AssetDescriptor kCaptionDescriptor;
