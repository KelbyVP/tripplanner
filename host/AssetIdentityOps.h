#pragma once

#include "DayIdentity.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QUrl>

/// The read-only calendar half of a descriptor (Brief 10 K2).
struct AssetIdentityOps {
    QUrl (*tripByIdUrl)(const QUrl &base, const QString &tripId);
    QUrl (*tripListUrl)(const QUrl &base);
    QUrl (*listUrl)(const QUrl &base, const QString &parentId, int page);
    /// K-12. The trip's segments, paged like the days list.
    QUrl (*segmentListUrl)(const QUrl &base, const QString &parentId, int page);
    /// K9 steps 2 and 3. An empty object means "do not guess".
    QJsonObject (*pickTrip)(const QJsonArray &items, const QString &reservation);
    DayIdentitySnapshot (*projectAll)(const QJsonObject &tripJson,
                                      const QJsonArray &items,
                                      const QJsonArray &segmentItems,
                                      const QDate &liveDate);
    bool (*cacheRead)(const QString &root, DayIdentitySnapshot *out);
    bool (*cacheWrite)(const QString &root, const DayIdentitySnapshot &snapshot);
};
