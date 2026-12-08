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
    /// Whether a chain reset may drop this request.
    ///
    /// Defect D-16. A login is not one chain's request any more: the channels of
    /// a session share it, and a waiter's continuation runs only when the
    /// leader's reply arrives. `AssetChannel::resetPipeline` cancels the chain
    /// it replaces, and cancelling the login there strands every waiter on a run
    /// that never settles - no request in the air, no error, and no retry. A
    /// Kept request survives `cancelAll` and does not count towards
    /// `pendingCount`, because a login in the air is not a chain in the air. A
    /// named `cancel` and the destructor still reach it.
    enum class Lifetime { Cancellable, Kept };

    explicit AssetReplyRouter(IAssetTransport &transport);
    ~AssetReplyRouter();

    void setDeviceId(const QString &deviceId);
    void setDeviceIdProvider(std::function<QString()> provider);
    QString deviceId() const;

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
    void remember(const QString &id, std::function<void(ArtworkReply)> done, Lifetime lifetime);

    IAssetTransport &m_transport;
    QHash<QString, std::function<void(ArtworkReply)>> m_pending;
    QHash<QString, std::function<void(ArtworkReply)>> m_kept;
    QString m_deviceId;
    std::function<QString()> m_deviceIdProvider;
    QMetaObject::Connection m_conn;
};
