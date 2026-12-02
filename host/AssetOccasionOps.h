#pragma once

#include "TripData.h"

#include <QJsonArray>
#include <QString>
#include <QUrl>
#include <QVector>

/// The read-only day-diary half of a descriptor (Brief 11 K2).
struct AssetOccasionOps {
    QUrl (*listUrl)(const QUrl &base, const QString &dayId);
    QVector<Occasion> (*map)(const QJsonArray &items, const QString &dayId,
                             const QString &allAboard);
    bool (*cacheRead)(const QString &root, const QString &dateKey, const QString &dayId,
                      QJsonArray *out);
    bool (*cacheWrite)(const QString &root, const QString &dateKey,
                       const QString &dayId, const QJsonArray &items);
};
