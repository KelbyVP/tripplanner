#include "DayIdentityDescriptor.h"

#include "ArtworkEnsure.h"
#include "DayIdentityCache.h"
#include "DayIdentityProject.h"

#include <QJsonValue>
#include <QUrlQuery>

// Brief 10 K2 and K4. Every day-identity specific is a value here: the three
// endpoint shapes, the K9 trip pick, the pure projection, and the interim
// store. AssetChannel runs them and learns nothing about trips or days.

namespace {

QUrl recordsUrl(const QUrl &base, const QString &collection)
{
    QUrl url(base);
    url.setPath(QStringLiteral("/api/collections/") + collection
                + QStringLiteral("/records"));
    return url;
}

QUrl dayIdentityTripByIdUrl(const QUrl &base, const QString &tripId)
{
    QUrl url = recordsUrl(base, QStringLiteral("trips"));
    url.setPath(url.path() + QLatin1Char('/') + tripId);
    return url;
}

QUrl dayIdentityTripListUrl(const QUrl &base)
{
    QUrl url = recordsUrl(base, QStringLiteral("trips"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("sort"), QStringLiteral("+start"));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    url.setQuery(query);
    return url;
}

/// The whole calendar, one page at a time. page is 1-based, and no request
/// carries an offset: the pager needs every row, in date order.
QUrl dayIdentityListUrl(const QUrl &base, const QString &tripId, int page)
{
    QUrl url = recordsUrl(base, QStringLiteral("days"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filter"),
                       QStringLiteral("trip=") + ArtworkEnsure::quoteFilter(tripId));
    query.addQueryItem(QStringLiteral("sort"), QStringLiteral("+date"));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    query.addQueryItem(QStringLiteral("page"), QString::number(page));
    url.setQuery(query);
    return url;
}

/// K-12. The trip's legs, one page at a time, sorted by start so the covering
/// rule's tiebreak reads the same order a human would. Same pager as the days
/// list above: a trip with more legs than a page must not lose the last of them
/// silently, which is exactly what a single wide request would do.
QUrl dayIdentitySegmentListUrl(const QUrl &base, const QString &tripId, int page)
{
    QUrl url = recordsUrl(base, QStringLiteral("segments"));
    QUrlQuery query;
    query.addQueryItem(QStringLiteral("filter"),
                       QStringLiteral("trip=") + ArtworkEnsure::quoteFilter(tripId));
    query.addQueryItem(QStringLiteral("sort"), QStringLiteral("+start"));
    query.addQueryItem(QStringLiteral("perPage"), QStringLiteral("50"));
    query.addQueryItem(QStringLiteral("page"), QString::number(page));
    url.setQuery(query);
    return url;
}

/// K9 steps 2 and 3. A reservation match wins; otherwise only a single listed
/// row is a pick. Never guess among many trips.
QJsonObject dayIdentityPickTrip(const QJsonArray &items, const QString &reservation)
{
    if (!reservation.isEmpty()) {
        for (const QJsonValue &value : items) {
            const QJsonObject row = value.toObject();
            if (row.value(QStringLiteral("reservation")).toString() == reservation)
                return row;
        }
        return {};
    }
    if (items.size() == 1)
        return items.first().toObject();
    return {};
}

DayIdentitySnapshot dayIdentityProjectAll(const QJsonObject &tripJson,
                                          const QJsonArray &items,
                                          const QJsonArray &segmentItems,
                                          const QDate &liveDate)
{
    return DayIdentityProject::projectSnapshot(tripJson, items, segmentItems, liveDate);
}

bool dayIdentityCacheRead(const QString &root, DayIdentitySnapshot *out)
{
    if (root.isEmpty())
        return false; // no configured root is a miss, never the working directory
    return DayIdentityCache(root).read(out);
}

bool dayIdentityCacheWrite(const QString &root, const DayIdentitySnapshot &snapshot)
{
    if (root.isEmpty())
        return false;
    return DayIdentityCache(root).write(snapshot);
}

} // namespace

const AssetDescriptor kDayIdentityDescriptor{
    QLatin1StringView("day-identity"),
    QLatin1StringView("days"),
    true,
    false,
    nullptr,
    nullptr,
    nullptr,
    {nullptr, nullptr},
    0,
    {
        dayIdentityTripByIdUrl,
        dayIdentityTripListUrl,
        dayIdentityListUrl,
        dayIdentitySegmentListUrl,
        dayIdentityPickTrip,
        dayIdentityProjectAll,
        dayIdentityCacheRead,
        dayIdentityCacheWrite,
    },
};
