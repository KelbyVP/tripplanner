#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QUrl>

/// The opt-in group half of a descriptor (Brief 14). The first op-block that writes.
struct AssetGroupOps {
    QUrl (*travelerProbeUrl)(const QUrl &base, const QString &userId);
    QUrl (*dayByDateUrl)(const QUrl &base, const QString &date);
    QUrl (*listUrl)(const QUrl &base, const QString &tripId);
    QUrl (*createUrl)(const QUrl &base);
    QJsonObject (*createBody)(const QString &status, bool hasSlack, int slackMinutes,
                              const QString &tripId, const QString &dayId,
                              const QString &scope);
    bool (*actorAllowed)(const QString &email);
    bool (*cacheRead)(const QString &root, const QString &userId, bool *listed,
                      QJsonArray *items);
    bool (*cacheWrite)(const QString &root, const QString &userId, bool listed,
                       const QJsonArray &items);
    bool (*pendingRead)(const QString &root, const QString &actorKey, QJsonObject *out);
    bool (*pendingWrite)(const QString &root, const QString &actorKey,
                         const QJsonObject &body);
    void (*pendingClear)(const QString &root, const QString &actorKey);
};
