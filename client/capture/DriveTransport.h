#pragma once

#include "capture/CaptureIndex.h"

#include <QByteArray>
#include <QJsonObject>
#include <QSet>
#include <QString>

#include <functional>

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
    /// The production wire keeps this the PR 1 stub (false, no HTTP); real
    /// uploads go through putFileLater.
    virtual bool putFile(const DriveBackupTarget &target,
                         const CaptureRecord &row,
                         const QByteArray &bytes) = 0;

    /// The target account's reported free space, or a negative number when it
    /// cannot be determined. Unknown space decides nothing - a report without
    /// a number cannot mark a row `pending_too_large`, and a pass without a
    /// number still tries the file that is there. The production wire keeps
    /// this the PR 1 stub (-1, no HTTP); the pass caches free space through
    /// refreshFree and never reads this.
    virtual qint64 freeBytes(const DriveBackupTarget &target) = 0;

    /// Asynchronous free-space query seam. The default implementation forwards
    /// synchronously to freeBytes(target) so fake transports work unchanged,
    /// while the production wire queries Google Drive about?fields=storageQuota
    /// without blocking an event loop.
    virtual void queryFreeBytesAsync(const DriveBackupTarget &target,
                                     const std::function<void(qint64)> &done);

    /// The real upload seam. `absolutePath` is the capture file the plan
    /// opened; the wire opens it on a worker and posts a multipart body.
    /// `done(true)` when the bytes were accepted, `done(false)` when the open
    /// failed or the wire refused. The default here is the client fallback: it
    /// opens the path itself, calls the sync putFile with the bytes, and runs
    /// done before returning - so the plan works with or without the wire.
    virtual void putFileLater(const DriveBackupTarget &target,
                              const CaptureRecord &row,
                              const QString &absolutePath,
                              const std::function<void(bool)> &done);

    /// Optional sanitized `index.json` backup manifest upload seam. Default
    /// implementation completes cleanly without invoking per-row `putFile`.
    virtual void putManifestLater(const DriveBackupTarget &target,
                                  const QByteArray &manifestBytes,
                                  const std::function<void(bool)> &done);

    /// Optional remote folder listing seam for `verifyRestore`. Returns true
    /// when the transport supports remote inventory listing and fills `outIds`
    /// with uploaded record IDs (and `"index.json"` when the manifest exists).
    virtual bool listRemoteItems(const DriveBackupTarget &target,
                                 QSet<QString> *outIds);
};
