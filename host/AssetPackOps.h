#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QUrl>

/// The packing-plan half of a descriptor (Brief 17).
struct AssetPackOps {
    QUrl (*scopesUrl)(const QUrl &base);
    QUrl (*plansUrl)(const QUrl &base, const QString &tripId);
    QJsonObject (*statesOf)(const QJsonObject &plan);
    QJsonObject (*tapStates)(const QJsonObject &states, const QStringList &includeIds,
                             const QString &itemId, bool packed);
    bool (*emailAllowed)(const QString &email);
    QString (*sanitizeEmail)(const QString &email);
    bool (*isWardrobeMember)(const QJsonArray &scopes, const QString &userId);
    bool (*isWardrobeEditor)(const QJsonArray &scopes, const QString &userId);
    QJsonArray (*visiblePlans)(const QJsonArray &items);
    bool (*cacheRead)(const QString &root, const QString &email, const QString &tripId,
                      QJsonObject *out);
    bool (*cacheWrite)(const QString &root, const QString &email, const QJsonObject &doc);
    void (*cacheClearTrip)(const QString &root, const QString &email, const QString &tripId);
};
