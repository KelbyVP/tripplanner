#pragma once

#include "AssetReplyRouter.h"

#include <QMap>
#include <QSet>
#include <QString>
#include <QVector>
#include <functional>

class IAssetTransport;
class WriteQueue;

class SyncPushChannel
{
public:
    using SettledHook = std::function<void(QString)>;

    SyncPushChannel(IAssetTransport &transport, std::function<QString()> bearer);

    void setBaseUrl(const QString &url);
    void setDeviceId(const QString &deviceId);
    void setQueue(WriteQueue *queue);
    void flush();

    /// Replaces all settled hooks with `hook` as the first entry.
    void setSettledHook(SettledHook hook);
    /// Appends `hook` without overwriting existing settled hooks.
    void addSettledHook(SettledHook hook);

    QString lastError() const;

private:
    void sendCollections(const QString &bearer);
    void finish(const QString &collection, const ArtworkReply &reply);

    AssetReplyRouter m_router;
    std::function<QString()> m_bearer;
    QVector<SettledHook> m_settledHooks;
    QString m_baseUrl;
    QString m_refreshedBearer;
    WriteQueue *m_queue{nullptr};
    QSet<QString> m_inFlight;
    bool m_refreshingBearer{false};
    QString m_flushError;
    QMap<QString, QString> m_trouble;
};
