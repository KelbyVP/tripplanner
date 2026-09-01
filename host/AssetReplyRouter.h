#pragma once

#include "IAssetTransport.h"

#include <QHash>
#include <QMetaObject>
#include <QString>
#include <QUrl>
#include <functional>

/// Maps a request id to one continuation. Dtor disconnects.
class AssetReplyRouter
{
public:
    explicit AssetReplyRouter(IAssetTransport &transport);
    ~AssetReplyRouter();

    QString get(const QUrl &url, const QString &bearer,
                std::function<void(ArtworkReply)> done);
    QString post(const QUrl &url, const QString &bearer, const QByteArray &json,
                 std::function<void(ArtworkReply)> done);
    QString patch(const QUrl &url, const QString &bearer, const QByteArray &json,
                  std::function<void(ArtworkReply)> done);

    void cancel(const QString &requestId);
    void cancelAll();
    int pendingCount() const;

private:
    void remember(const QString &id, std::function<void(ArtworkReply)> done);

    IAssetTransport &m_transport;
    QHash<QString, std::function<void(ArtworkReply)>> m_pending;
    QMetaObject::Connection m_conn;
};
