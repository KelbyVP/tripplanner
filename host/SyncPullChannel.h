#pragma once

#include "IAssetTransport.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QStringList>
#include <functional>
#include <memory>

class AssetReplyRouter;
class AssetChannel;

/// Pulls the twinned synced set from the server into local memory, and the
/// packing plans into the pack screen (TDD 01 step 3.6 remainder).
///
/// Two pulls, one call. The pack pull is the one this class has always made:
/// `AssetChannel::ensurePack()`, the descriptor-driven fetch the Pack screen
/// paints from. The route pull is the rest of the synced set - one
/// `GET /api/tp/sync/pull` carrying every collection the pack declares, each
/// row gated server-side on its own template's list rule - and its answer is
/// kept per collection and read back with `pulledRows()`. Nothing is applied
/// to a store here: that is the next step's business, and whoever installs
/// `setPulledHook` hears one call per landed answer.
///
/// The route GET needs a bearer, and the bearer is asked at send time - the
/// same rule the push channel keeps, because a copy taken at wiring time is
/// the stale one by the first pull. A pull that runs before any channel has
/// authenticated sends no route GET and records no error: nothing was owed
/// yet, and the next pull (push settle, pack refresh) sends it. The pack pull
/// has no such gate - `ensurePack` authenticates for itself.
///
/// In-flight requests are skipped to avoid redundant fetches, pack and route
/// both. The pack's own rules stand unchanged: 200 with valid rev + item_states
/// updates last-good; non-200 and missing rev do not. The route half is
/// fail-closed in the same key: a non-200, and a 200 whose body names no
/// collection or a collection without a rows list, answer `pullLastError()`
/// and leave nothing behind - a 200 that says nothing is not "nothing to
/// pull", it is an answer this build cannot read.
class SyncPullChannel
{
public:
    /// @param transport Not owned; must outlive this. Builds the route half's
    ///                  own router. The packing pack half keeps going through
    ///                  the channel, which has its own.
    /// @param bearer    Asked once per pull. Empty means "not signed in yet":
    ///                  the pack pull still runs, the route GET does not.
    /// @param channel   Not owned; may be null until `setChannel`.
    SyncPullChannel(IAssetTransport &transport, std::function<QString()> bearer,
                    AssetChannel *channel = nullptr);
    explicit SyncPullChannel(AssetChannel *channel = nullptr);

    void setBaseUrl(const QString &url);
    void setDeviceId(const QString &deviceId);
    void setChannel(AssetChannel *channel);

    /// Pack pull, then - when a bearer exists - the route GET.
    void pull();
    bool inFlight() const;
    QString lastError() const;

    /// Why the last route GET did not finish, or empty when it did. A sentence
    /// for a person, never a code a caller branches on. The pack pull's own
    /// answer keeps living in `lastError()`; the two halves are independent
    /// and a route refusal does not unmake a pack that landed.
    QString pullLastError() const;

    /// The collections the last landed answer carried, in the wire order, so
    /// a diff of two answers is readable. Empty after a refused answer.
    QStringList pulledCollections() const;

    /// One collection's rows from the last landed answer, each
    /// `{uuid, rev, values}`. Empty for a collection the answer did not carry.
    QJsonArray pulledRows(const QString &collection) const;
    QJsonArray pulledDeleted(const QString &collection) const;

    /// Called once per landed route answer, after it is stored. Not owned, and
    /// it must outlive this: the caller that installs a hook is the caller
    /// that owns both objects.
    void setPulledHook(std::function<void()> hook);

private:
    void pullRoute(const QString &bearer);
    void finishRoute(const ArtworkReply &reply);

    AssetChannel *m_channel{nullptr};
    std::function<QString()> m_bearer;
    QString m_baseUrl;
    bool m_inFlight{false};
    QString m_lastError;
    /// The transport the route half rides, as the constructor was handed it.
    /// Null for the channel-only constructor, which borrows the channel's.
    IAssetTransport *m_transport{nullptr};
    std::unique_ptr<AssetReplyRouter> m_router;
    bool m_routeInFlight{false};
    QString m_routeError;
    QString m_deviceId;
    QString m_refreshedBearer;
    QStringList m_pulledNames;
    QMap<QString, QJsonArray> m_pulled;
    QMap<QString, QJsonArray> m_pulledDeleted;
    std::function<void()> m_pulledHook;
};
