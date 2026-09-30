#pragma once

#include "capture/CaptureIndex.h"

#include <kvp/auth/secretstore.h>

#include <QHash>
#include <QJsonObject>
#include <QSet>
#include <QString>
#include <QVector>

#include <functional>
#include <memory>

/// The in-process seam default (D12). It keeps nothing on disk: a store that
/// forgets on process death is honest about being a default, and reconnecting
/// mints the same token_ref. Public rather than file-private because the
/// production composition root must wire the SAME store to the backup plan
/// and to the wire that resolves a token_ref at send time - two stores would
/// mean a connect that stores a token an upload can never read back.
class DriveProcessSecretStore final : public kvp::auth::ISecretStore
{
public:
    kvp::Result<QString> secret(const QString &key) const override;
    kvp::Result<void> setSecret(const QString &key, const QString &value) override;
    kvp::Result<void> clearSecret(const QString &key) override;

private:
    QHash<QString, QString> m_values;
};

/// One traveler's own Drive destination - the local half of a `backup_targets`
/// row (access-control-contract.md:340). Owner-only, one row per scope, held
/// by a unique index on `scope`. The fields are the collection's: `provider`,
/// `account_id`, `folder_id`, `token_ref`, `encrypt`, `key_ref`. `token_ref`
/// names where the OAuth token rests in the platform secret store and is
/// never the token itself; `encrypt` defaults off, because encryption is a
/// separate choice (app-spec 3.5), and an unset `key_ref` is the same fact.
struct DriveBackupTarget
{
    QString scopeId;
    QString provider;
    QString accountId;
    QString folderId;
    QString tokenRef;
    bool encrypt{false};
    QString keyRef;

    QJsonObject toJson() const;
};

/// The space report. It informs and does not block (app-spec 3.5): a
/// shortfall is a number a traveler reads, never a gate on a capture or on
/// a backup pass, and the file that fits still goes up.
struct DriveSpaceReport
{
    qint64 neededBytes{0};
    qint64 freeBytes{0};
    bool fits{false};
};

/// The Drive wire, abstract so the backup plan is decided without a socket.
/// The production implementation lives in host/, inside the same network
/// exception the artwork channel already has: the client tree refuses Qt
/// Network and a URL scheme, so this side decides and that side sends.
class DriveTransport
{
public:
    virtual ~DriveTransport() = default;

    /// Puts one capture's bytes into the target's folder. `false` means the
    /// wire refused: the plan records `failed` and the phone keeps the file.
    virtual bool putFile(const DriveBackupTarget &target,
                         const CaptureRecord &row,
                         const QByteArray &bytes) = 0;

    /// The target account's reported free space, or a negative number when it
    /// cannot be determined. Unknown space decides nothing - a report without
    /// a number cannot mark a row `pending_too_large`, and a pass without a
    /// number still tries the file that is there.
    virtual qint64 freeBytes(const DriveBackupTarget &target) = 0;
};

/// The Drive sign-in, abstract so the offer can start it without a socket,
/// exactly as the plan decides without one. The client tree refuses Qt
/// Network, so whatever opens the consent page lives behind this seam; tests
/// wire a fake that completes in-process. The completion carries the account
/// and folder the person consented to and the token the consent returned -
/// or an empty token, which is no consent and must store nothing.
class DriveSignIn
{
public:
    virtual ~DriveSignIn() = default;

    virtual void startSignIn(const QString &scopeId,
                             const std::function<void(const QString &accountId,
                                                      const QString &folderId,
                                                      const QString &token)> &completion) = 0;
};

/// The per-traveler backup plan over a CaptureIndex (product-spec 14.6,
/// app-spec 3.5, TDD-01 C27/D26). Each traveler's memories back up to that
/// traveler's own Google Drive; nobody's private media lands in another
/// person's account. Google Photos is refused as a destination - Drive and
/// Photos are two different products. Decline is allowed and must never fall
/// back to anyone else's account (D26). Photo, video, and voice taken in the
/// app (`source = app_capture`) are included; imported media is nobody's
/// backup decision to make for them.
///
/// The decisions are the four the plan owns: `pending`, `uploaded`, `failed`,
/// and `pending_too_large`. No target leaves every row `local_only` (Brief 15
/// K13 base state) - that state is the index's, and the plan does not touch
/// what it does not decide. The plan never deletes a capture file: the phone
/// file stays the original, and a copy that failed leaves it exactly where
/// it was.
class DriveBackupController
{
public:
    /// The index is not owned. Rows are read through it; the capture files
    /// stay exactly where the index put them.
    explicit DriveBackupController(CaptureIndex *index);

    /// The wire. Not owned. Without one, a connected target still decides:
    /// its rows go out `pending`, queued for the next pass that has a wire.
    void setTransport(DriveTransport *transport);

    /// Production wires the platform secret store here (D12's seam - the one
    /// place that knows where a secret lives). The default keeps tokens
    /// in-process, so a host that has not wired the platform keychain yet
    /// still connects and the token_ref law still holds.
    void setSecretStore(kvp::auth::ISecretStore *store);

    /// Connects this scope's own Drive. Refuses everything that is not
    /// google_drive - a photos account is never a destination - and refuses
    /// an empty token. The token goes to the secret store under a minted
    /// token_ref; only that reference is kept on the target. A store that
    /// cannot keep the secret fails the connect rather than pretending.
    /// The owner connecting their own account is a fresh decision: it lifts
    /// an earlier decline, which was a decline of the offer, not of their
    /// own account.
    bool connectTarget(const QString &scopeId, const QString &provider,
                       const QString &accountId, const QString &folderId,
                       const QString &token);

    bool hasTarget(const QString &scopeId) const;
    /// The scope's target, or a default-built one when there is none.
    DriveBackupTarget targetFor(const QString &scopeId) const;

    /// D26. Records the decline, forgets any target the scope had, and
    /// clears the token the store kept for it. Nothing falls back to
    /// somebody else's account.
    void decline(const QString &scopeId);
    bool declined(const QString &scopeId) const;

    /// The space report for one scope: what is still to send, what the
    /// target account reports free, and whether the two fit. With no target
    /// or no wire the free side is zero and nothing fits - a fact, not a
    /// block on anything.
    DriveSpaceReport spaceReport(const QString &scopeId) const;

    /// One backup pass over one scope, returning every app_capture row of
    /// that scope with its `backup` decided:
    ///   declined or no target          -> untouched, stays `local_only`
    ///   already `uploaded`             -> stays, and is not sent twice
    ///   above the reported free space  -> `pending_too_large`, kept on the
    ///                                     device (product-spec 14.6)
    ///   the wire refused / file unread -> `failed`
    ///   the wire took the bytes        -> `uploaded`
    ///   a target with no wire          -> `pending`
    QVector<CaptureRecord> drain(const QString &scopeId);

private:
    QVector<CaptureRecord> scopeRows(const QString &scopeId) const;

    CaptureIndex *m_index;
    DriveTransport *m_transport{nullptr};
    kvp::auth::ISecretStore *m_secrets{nullptr};
    std::unique_ptr<kvp::auth::ISecretStore> m_ownSecrets;
    QHash<QString, DriveBackupTarget> m_targets;
    QSet<QString> m_declined;
};
