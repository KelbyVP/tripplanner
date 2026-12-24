#pragma once

#include <kvp/auth/session.h>
#include <kvp/core/singleflight.h>

#include <QString>

#include <map>
#include <memory>

/// One traveler's session with the server, and the gate that keeps it to one
/// login at a time.
///
/// Defect D-16. There is one AssetChannel per asset type - seven of them on an
/// ArtworkSession - and the login was a private act of each: every channel
/// asked its own session "am I authenticated?", every one answered no, and
/// every one POSTed. Five of the seven carry the SAME credentials (artwork,
/// captions, day identity, occasions, group; only packing and memories are
/// split off, Brief 17 K4 and Brief 18), so a cold start signed one traveler in
/// five times. Production logged each, which is the run of "Failed to send
/// login alert" rows in /api/logs where a person signed in once.
///
/// `outcome` and `error` are the leader's result held for the waiters to read.
/// A channel paints its own chrome from them, because the state a failed login
/// puts a screen into is the channel's (K4), not the login's.
struct AssetLogin {
    /// The one home for the bearer AND for who it belongs to. A channel mirrors
    /// both into its own fields for the request path to read, and never stores
    /// a second copy here: a failed login clears the session, and a duplicate
    /// beside it would have to be remembered separately - which is how a stale
    /// `created_by` outlives the login that earned it.
    kvp::auth::AuthSession session{{kvp::auth::AuthMethod::Password,
                                    kvp::auth::AuthMethod::InviteRedemption}};
    kvp::core::SingleFlight gate;
    QString outcome;
    QString error;
    QString refreshableBearer;
    QString bearerUserId;
};

/// The logins an application holds, ONE PER IDENTITY.
///
/// Keyed by host and credentials, never shared app-wide. Packing and memories
/// sign in as other travelers, and `checkinActorAllowed` reads the email off
/// the login: a channel riding another channel's token would act as the wrong
/// person, which is the scope-crossing accident `docs/access-control-contract.md`
/// exists to prevent. Coalescing is worth one duplicate request, never that.
class AssetLoginPool
{
public:
    /// The entry for these credentials, created on first ask. The reference is
    /// stable for the life of the pool: an in-flight login holds it across the
    /// reply, and a later identity must not move it.
    AssetLogin &loginFor(const QString &baseUrl, const QString &email, const QString &password);

    /// How many distinct identities this pool has been asked for. The count a
    /// test reads to prove two channels shared one login, or did not.
    int identities() const;

private:
    /// std::map, not QHash: the value is move-only, and a node of this map
    /// never moves - an in-flight login holds its entry by reference across
    /// the reply, and a later identity arriving must not relocate it.
    std::map<QString, std::unique_ptr<AssetLogin>> m_byIdentity;
};
