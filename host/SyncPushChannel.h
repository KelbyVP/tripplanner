#pragma once

#include "AssetReplyRouter.h"

#include <QMap>
#include <QSet>
#include <QString>
#include <functional>

class IAssetTransport;
class WriteQueue;

/// Carries this device's queued writes to `POST /api/tp/sync/push` and applies
/// the answer (TDD 01 step 3.6, section 6.9 pass 1, writer's side).
///
/// `kvp::sync::OfflineQueue` has no transport on purpose - that is what lets
/// the whole merge be tested without a socket - so something has to be the
/// thing that reaches a server. Until this class nothing was, and the
/// consequence was not theoretical: `ArtworkSession` installed no queue,
/// `DayTripRepository::canEditChecklist()` requires one, and the Pack screen
/// shipped read-only.
///
/// It lives in `host/` because that is the one home allowed to touch the
/// network, and it knows nothing about packing, or days, or any descriptor: it
/// drains every collection the registry declares. The write it carries decides
/// its own merge, because the envelope on disk holds the base and the rev the
/// writer saw.
///
/// **The bearer is a function, not a string.** The token belongs to whichever
/// channel authenticated (Brief 17 K4 gives packing its own identity), it is
/// replaced when that channel re-auths, and a copy taken at wiring time would
/// be the stale one by the first flush. Asking at send time also means an
/// unauthenticated device sends nothing rather than an anonymous push the route
/// answers with 403.
///
/// **Nothing is ever dropped here.** A send that never landed, an answer this
/// build cannot read, and a row the server refused all leave the write where it
/// is: queued, or held with the reason. Only a line of the server's answer
/// settles anything, and `WriteQueue::settle` is what applies it.
class SyncPushChannel
{
public:
    /// @param transport Not owned; must outlive this.
    /// @param bearer    Asked once per request. Empty means "not signed in
    ///                  yet", which sends nothing.
    SyncPushChannel(IAssetTransport &transport, std::function<QString()> bearer);

    /// The server root, scheme and host, as the environment gives it. Empty
    /// sends nothing: this class never compiles in a URL (Brief 06b K17), and
    /// the no-network gate is why this sentence does not spell one either.
    void setBaseUrl(const QString &url);
    void setDeviceId(const QString &deviceId);

    /// The queue to drain. Not owned; may be null, which sends nothing.
    void setQueue(WriteQueue *queue);

    /// Sends everything waiting, at most one request per collection.
    ///
    /// Safe to call on any event a screen has - a tap, a refresh, a reconnect -
    /// because a collection already in flight is skipped: one row has one
    /// envelope, and sending it twice would ask the server to decide the same
    /// merge against a rev its own first answer had already bumped.
    void flush();

    /// Called with a collection name when the server has answered for it and
    /// the queue has taken that answer.
    ///
    /// It exists because a settled write leaves the caller's copy of the row
    /// WRONG in two ways, and the second one bites: the value it holds is the
    /// one the write replaced, and the `rev` it holds is one the server has
    /// already bumped past. Painting the first is a tick that unticks itself
    /// the moment the save succeeds; sending the second is the next tap
    /// arriving with a base_rev nobody holds, which 6.9 calls a conflict. So
    /// whoever owns the row re-reads it here.
    ///
    /// Not owned, and it must outlive this: the caller that installs a hook is
    /// the caller that owns both objects.
    void setSettledHook(std::function<void(QString)> hook);

    /// Why the last flush did not finish, or empty when it did. A sentence for
    /// a person, never a code a caller branches on.
    ///
    /// It is kept PER COLLECTION, because a flush drains every collection the
    /// registry declares and their answers come back independently. One string
    /// meant the last reply spoke for the whole flush: a packing write that
    /// never landed was reported to nobody the moment a sibling collection
    /// answered cleanly - the same "refusal reported to nobody" this class
    /// closed for the settle path, one level out. A collection's own next
    /// answer is the only thing that clears its reason.
    QString lastError() const;

private:
    void finish(const QString &collection, const ArtworkReply &reply);

    AssetReplyRouter m_router;
    std::function<QString()> m_bearer;
    std::function<void(QString)> m_settled;
    QString m_baseUrl;
    WriteQueue *m_queue{nullptr};
    QSet<QString> m_inFlight;
    /// Why this flush never got as far as a request - no address, no token.
    /// Cleared by the first flush that does send, because it is a fact about
    /// the attempt rather than about any one collection.
    QString m_flushError;
    /// Why each collection's last answer did not finish, by collection. A
    /// QMap so `lastError()` picks the same one every time.
    QMap<QString, QString> m_trouble;
};
