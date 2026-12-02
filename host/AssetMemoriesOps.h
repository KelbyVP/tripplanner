#pragma once

#include "capture/CaptureIndex.h"

#include <QJsonObject>
#include <QString>
#include <QUrl>

/// Brief 18. The memories descriptor, run by AssetChannel. There is no
/// MemoriesChannel class: list and file-token live here as values.
struct AssetMemoriesOps {
    QUrl (*listUrl)(const QUrl &base, int page, int perPage);
    QUrl (*fileUrl)(const QUrl &base, const QString &id, const QString &file);
    QUrl (*tokenUrl)(const QUrl &base);
    bool (*emailAllowed)(const QString &email);
    QString (*mediaName)(const QJsonObject &row);
    CaptureRecord (*toRecord)(const QJsonObject &row);
};
