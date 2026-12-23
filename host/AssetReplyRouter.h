#pragma once

#include "IAssetTransport.h"

#include <QHash>
#include <QMetaObject>
#include <QString>
#include <QUrl>
#include <functional>
#include <memory>

/// Maps a request id to one continuation. Dtor disconnects.
class AssetReplyRouter
{
public:
    enum class Lifetime { Cancellable, Kept };

    using UnauthorizedRefreshFn = std::function<void(
        const QString &failedBearer,
        std::function<void(const QString &freshBearer)> done)>;

    explicit AssetReplyRouter(IAssetTransport &transport);
    ~AssetReplyRouter();

    void setDeviceId(const QString &deviceId);
    void setDeviceIdProvider(std::function<QString()> provider);
    QString deviceId() const;

    void setUnauthorizedRefreshHandler(UnauthorizedRefreshFn handler);

    QString get(const QUrl &url, const QString &bearer,
                std::function<void(ArtworkReply)> done);
    QString post(const QUrl &url, const QString &bearer, const QByteArray &json,
                 std::function<void(ArtworkReply)> done,
                 Lifetime lifetime = Lifetime::Cancellable);
    QString patch(const QUrl &url, const QString &bearer, const QByteArray &json,
                  std::function<void(ArtworkReply)> done);
    QString destroy(const QUrl &url, const QString &bearer,
                    std::function<void(ArtworkReply)> done);

    void cancel(const QString &requestId);
    void cancelAll();
    int pendingCount() const;

private:
    enum class Verb { Get, Post, Patch, Delete };
    QString dispatch(Verb verb, const QUrl &url, const QString &bearer,
                     const QByteArray &json, std::function<void(ArtworkReply)> done,
                     Lifetime lifetime, bool allowUnauthorizedRetry);
    void remember(const QString &id, std::function<void(ArtworkReply)> done, Lifetime lifetime);

    IAssetTransport &m_transport;
    QHash<QString, std::function<void(ArtworkReply)>> m_pending;
    QHash<QString, std::function<void(ArtworkReply)>> m_kept;
    QString m_deviceId;
    std::function<QString()> m_deviceIdProvider;
    UnauthorizedRefreshFn m_unauthorizedRefresh;
    std::shared_ptr<bool> m_alive{std::make_shared<bool>(true)};
    QMetaObject::Connection m_conn;
};
