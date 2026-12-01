#pragma once

#include "DayIdentity.h"
#include "TripData.h"
#include "capture/CaptureIndex.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QLatin1StringView>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVector>

/// PocketBase records list for one collection. The descriptors share this
/// path; each one adds its own query.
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
    /// K-12. The trip's `segments`, paged like the days list. The vehicle name
    /// is a per-day answer resolved from these rows, so the calendar refresh
    /// fetches them; the endpoint is a value here for the same reason every
    /// other one is - the channel learns nothing about segments.
    QUrl (*segmentListUrl)(const QUrl &base, const QString &parentId, int page);
    /// K9 steps 2 and 3. An empty object means "do not guess".
    QJsonObject (*pickTrip)(const QJsonArray &items, const QString &reservation);
    /// The segments are a separate argument, not folded into `items`: they are
    /// a different collection with a different shape, and the projection is the
    /// one place allowed to decide what a day's vehicle is.
    DayIdentitySnapshot (*projectAll)(const QJsonObject &tripJson,
                                      const QJsonArray &items,
                                      const QJsonArray &segmentItems,
                                      const QDate &liveDate);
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

/// The opt-in group half of a descriptor (Brief 14 K15, K16, K23, K25).
///
/// Artwork, caption, day identity and occasions leave every slot null, exactly
/// as they do with AssetIdentityOps and AssetOccasionOps above, so AssetChannel's
/// group path is inert for them and a fifth asset type is a descriptor rather
/// than a GroupChannel class. The endpoint shapes, the actor gate, the create
/// body, the store and the pending file all arrive here as VALUES.
///
/// This is the first op-block that WRITES. That is why the create body is a
/// function too: the one place that decides which columns a check-in carries is
/// a pure function beside the endpoint it posts to, so a position-shaped key
/// cannot be added by a caller that never read K5.
struct AssetGroupOps {
    /// K16 step 2. Does this login have a `travelers` row of its own? A login
    /// that does not is somebody's spare account, not a person on the pier.
    QUrl (*travelerProbeUrl)(const QUrl &base, const QString &userId);
    /// K25's fallback leg, the caption path's own shape. Used only when the
    /// Brief 10 snapshot has not already answered, because a date filter with no
    /// trip clause can select another trip's day.
    QUrl (*dayByDateUrl)(const QUrl &base, const QString &date);
    /// K6 and K10. The whole trip's feed, newest first, with the author
    /// expanded, wide enough that one busy traveler cannot push another off it.
    QUrl (*listUrl)(const QUrl &base, const QString &tripId);
    QUrl (*createUrl)(const QUrl &base);
    /// K5, K8. status plus the resolved ids, and the tap-time slack only when
    /// there was one. An absent slack is absent from the body: it must not
    /// arrive as a very tight zero.
    QJsonObject (*createBody)(const QString &status, bool hasSlack, int slackMinutes,
                              const QString &tripId, const QString &dayId,
                              const QString &scope);
    /// K16 step 1, read off the login before a socket is opened.
    bool (*actorAllowed)(const QString &email);
    /// K23. Exactly {listed, items:[raw rows]} at group/<userId>.json. A hit
    /// carrying an empty array is an answered empty day, not a miss, so the hit
    /// is reported through the return value.
    bool (*cacheRead)(const QString &root, const QString &userId, bool *listed,
                      QJsonArray *items);
    bool (*cacheWrite)(const QString &root, const QString &userId, bool listed,
                       const QJsonArray &items);
    /// K6. One pending create per user. The newest tap replaces the one before
    /// it, and the tick is what sends it.
    ///
    /// Keyed on the LOGIN, not on the user id the store above uses: a tap can
    /// land before the first auth reply does, and a file keyed on an id nobody
    /// knows yet is a file that is never written. Two logins on one device
    /// still get two files, so a queued tap cannot be sent as somebody else.
    bool (*pendingRead)(const QString &root, const QString &actorKey, QJsonObject *out);
    bool (*pendingWrite)(const QString &root, const QString &actorKey,
                         const QJsonObject &body);
    void (*pendingClear)(const QString &root, const QString &actorKey);
};

/// The packing-plan half of a descriptor (Brief 17 K1, K4, K11, K25).
///
/// Artwork, caption, day identity, occasions and check-ins leave every slot
/// null, so AssetChannel's packing path is inert for them. A sixth asset type
/// is a descriptor rather than a PackingChannel class. Credentials, last-good
/// file, wardrobe gates and the tap rules all arrive here as VALUES.
///
/// D-1: there is no items URL and no PATCH body. Migration 020 step 1.20
/// deleted `items.state` and moved per-trip state onto the plan, so the read is
/// a field of the row `plansUrl` already fetched and the write is one envelope
/// on the shared offline queue, which `DayTripRepository` owns.
struct AssetPackOps {
    QUrl (*scopesUrl)(const QUrl &base);
    QUrl (*plansUrl)(const QUrl &base, const QString &tripId);
    /// `packing_plans.item_states` off one plan row: item id to state.
    QJsonObject (*statesOf)(const QJsonObject &plan);
    /// K9's rules over the states on screen, answering with the whole new map
    /// or with nothing when the tap is refused. It decides; it never writes.
    QJsonObject (*tapStates)(const QJsonObject &states, const QStringList &includeIds,
                             const QString &itemId, bool packed);
    /// K4 / K25. Empty and artwork-client are idle before any packing call.
    bool (*emailAllowed)(const QString &email);
    QString (*sanitizeEmail)(const QString &email);
    bool (*isWardrobeMember)(const QJsonArray &scopes, const QString &userId);
    bool (*isWardrobeEditor)(const QJsonArray &scopes, const QString &userId);
    /// Drop archived. Prefer active, then packed, then draft per traveler.
    QJsonArray (*visiblePlans)(const QJsonArray &items);
    bool (*cacheRead)(const QString &root, const QString &email, const QString &tripId,
                      QJsonObject *out);
    bool (*cacheWrite)(const QString &root, const QString &email, const QJsonObject &doc);
    /// Eligible empty 200 / 404 collection: drop this email's file for this trip.
    void (*cacheClearTrip)(const QString &root, const QString &email, const QString &tripId);
};

/// Brief 18 K6. The `memories` descriptor, run by the one AssetChannel
/// class. There is no MemoriesChannel: GET list + file-token GET live here
/// as values, so every older descriptor keeps a null memories slot.
struct AssetMemoriesOps {
    QUrl (*listUrl)(const QUrl &base, int page, int perPage);
    QUrl (*fileUrl)(const QUrl &base, const QString &id, const QString &file);
    QUrl (*tokenUrl)(const QUrl &base);
    bool (*emailAllowed)(const QString &email);
    QString (*mediaName)(const QJsonObject &row);
    CaptureRecord (*toRecord)(const QJsonObject &row);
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
    AssetGroupOps group;
    AssetPackOps pack;
    AssetMemoriesOps memories;
};

extern const AssetDescriptor kArtworkDescriptor;
extern const AssetDescriptor kCaptionDescriptor;
