#pragma once

#include "backup/DriveTargetStore.h"
#include "capture/CaptureIndex.h"
#include "capture/DriveSignIn.h"
#include "capture/DriveTransport.h"

#include <kvp/auth/secretstore.h>

#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

/// The space report. It informs and does not block (app-spec 3.5): a
/// shortfall is a number a traveler reads, never a gate on a capture or on
/// a backup pass, and the file that fits still goes up.
struct DriveSpaceReport
{
    qint64 neededBytes{0};
    qint64 freeBytes{0};
    bool fits{false};
};

struct DriveRestoreReport
{
    bool ok{false};
    bool manifestPresent{false};
    int expectedFiles{0};
    int verifiedFiles{0};
    QStringList missingIds;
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
    class DriveBackupController : public QObject
{
    Q_OBJECT
public:
    /// The index is not owned. Rows are read through it; the capture files
    /// stay exactly where the index put them. `root` is where targets.json and
    /// the secret file live; it is read once at construction and written after
    /// every connect or decline, so a fresh controller on the same root starts
    /// from what the last one left. `secrets` is the seam that knows where a
    /// token rests (D12) - one shared store, so a connect a host made can be
    /// resolved at send time. Neither is owned.
    explicit DriveBackupController(CaptureIndex *index, const QString &root,
                                 kvp::auth::ISecretStore &secrets);

    /// The wire. Not owned. Without one, a connected target still decides:
    /// its rows go out `pending`, queued for the next pass that has a wire.
    void setTransport(DriveTransport *transport);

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

    /// The completion the offer's Connect control calls once the sign-in has
    /// answered. It carries the account and folder the person consented to and
    /// whether the consent was good - never a token. On ok it stores the
    /// google_drive target for `scopeId`, whose token_ref names the record the
    /// wire already minted for that scope, then refreshes free space and runs
    /// the pass. On !ok it stores nothing.
    void completeConsent(const QString &scopeId, const QString &accountId,
                         const QString &folderId, bool ok);

    /// Called by the wire when Google reports invalid_grant. Clears the token
    /// the store kept for `scopeId` and forgets its target, but does not set
    /// declined - the traveler just needs to consent again, and a decline would
    /// be a false answer. The only writer of targets.json on this path.
    void noteGrantRevoked(const QString &scopeId);

    bool hasTarget(const QString &scopeId) const;
    /// The scope's target, or a default-built one when there is none.
    DriveBackupTarget targetFor(const QString &scopeId) const;

    /// D26. Records the decline, forgets any target the scope had, and
    /// clears the token the store kept for it. Nothing falls back to
    /// somebody else's account.
    void decline(const QString &scopeId);
    bool declined(const QString &scopeId) const;

    /// Fills the free-space cache for `scopeId` by asking the wire. The space
    /// report reads only that cache, so a call before the report decides the
    /// number; unknown (negative) space decides nothing.
    void refreshFree(const QString &scopeId);

    /// The free-space cache for `scopeId`, filled through refreshFree.
    qint64 queryFreeBytes(const QString &scopeId);

    /// The space report for one scope: what is still to send, what the
    /// target account reports free, and whether the two fit. With no target
    /// or no wire the free side is zero and nothing fits - a fact, not a
    /// block on anything. Reads only the cache refreshFree filled.
    DriveSpaceReport spaceReport(const QString &scopeId) const;

    /// One pass over one scope, sending each pending row through the wire's
    /// putFileLater with the absolute path the plan joins from the index's
    /// media root. Uses the queryFreeBytes result, never freeBytes, and is one
    /// pass per scope. Marks rows uploaded / failed / pending_too_large as the
    /// wire answers; a failed copy leaves the phone file untouched.
    void startPass(const QString &scopeId);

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

    /// Optional per-scope authenticated backup encryption (`encrypt` toggle).
    bool setEncryptionEnabled(const QString &scopeId, bool enabled);
    bool encryptionEnabled(const QString &scopeId) const;
    QByteArray encryptPayload(const QString &scopeId, const QByteArray &plaintext) const;
    QByteArray decryptPayload(const QString &scopeId, const QByteArray &ciphertext,
                              bool *ok = nullptr) const;

    /// Sanitized portable `index.json` backup manifest for one scope (no raw
    /// tokens, no local-only screening verdicts, no foreign scope rows).
    QByteArray buildSanitizedManifest(const QString &scopeId) const;
    QByteArray lastManifestBytes(const QString &scopeId) const;

    /// Checks remote manifest and uploaded capture presence for `scopeId`.
    DriveRestoreReport verifyRestore(const QString &scopeId) const;
    Q_INVOKABLE bool verifyRestoreOk(const QString &scopeId) const;

signals:
    /// One signal behind the offer's state: connected, and the space line the
    /// report answers with. The Memories ViewModel forwards it as driveChanged.
    void backupChanged();

private:
    /// An empty scope id matches only the sole non-declined target; otherwise
    /// the scope itself. Used by the pass and the report so a restored target
    /// on the device's own (empty) scope still backs up.
    QString resolveScope(const QString &scopeId) const;
    QVector<CaptureRecord> scopeRows(const QString &scopeId) const;
    void enqueueManifestForScope(const QString &resolvedScope, const DriveBackupTarget &target);
    void save() const;
    void load();

    CaptureIndex *m_index;
    DriveTransport *m_transport{nullptr};
    kvp::auth::ISecretStore &m_secrets;
    DriveTargetStore m_store;
    QHash<QString, DriveBackupTarget> m_targets;
    QSet<QString> m_declined;
    QHash<QString, qint64> m_freeCache;
    mutable QHash<QString, QByteArray> m_lastManifests;
};
