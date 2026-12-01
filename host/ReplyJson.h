#pragma once

#include "IAssetTransport.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

/// One parse of a transport body. A non-object body is an empty object, so a
/// caller that asks for `items` on a failed reply gets an empty list.
inline QJsonObject objectOf(const ArtworkReply &reply)
{
    const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
    return doc.isObject() ? doc.object() : QJsonObject();
}

inline QJsonArray itemsOf(const ArtworkReply &reply)
{
    return objectOf(reply).value(QStringLiteral("items")).toArray();
}
