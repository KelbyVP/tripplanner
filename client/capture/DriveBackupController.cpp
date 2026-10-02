#include "capture/DriveBackupController.h"

#include "JsonFileStore.h"

#include <QDir>
#include <QFile>
#include <QIODevice>
#include <QJsonDocument>
#include <QJsonObject>

namespace {

/// One backup_targets row per scope (unique index on scope), so the
/// reference is deterministic per scope and a reconnect replaces the stored
/// token rather than accumulating keys. It names a place in the secret
/// store; it is never the secret.
QString tokenRefFor(const QString &scopeId)
{
    return QStringLiteral("tripplanner.drive.token.%1").arg(scopeId);
}

} // namespace

// The client fallback for the wire's putFileLater: open the path, read the
// bytes, hand them to the sync putFile, and run done before returning. This is
// what a plan with no wire (or a fake wire) runs, so the pass works without
// reaching for Qt Network - which the client tree refuses.
void DriveTransport::putFileLater(const DriveBackupTarget &target,
                                  const CaptureRecord &row,
                                  const QString &absolutePath,
                                  const std::function<void(bool)> &done)
{
    QFile file(absolutePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (done)
            done(false);
        return;
    }
    const QByteArray bytes = file.readAll();
    file.close();
    const bool ok = !bytes.isEmpty() && putFile(target, row, bytes);
    if (done)
        done(ok);
}

QJsonObject DriveBackupTarget::toJson() const
{
    QJsonObject row;
    row.insert(QStringLiteral("scope"), scopeId);
    row.insert(QStringLiteral("provider"), provider);
    row.insert(QStringLiteral("account_id"), accountId);
    row.insert(QStringLiteral("folder_id"), folderId);
    row.insert(QStringLiteral("token_ref"), tokenRef);
    row.insert(QStringLiteral("encrypt"), encrypt);
    row.insert(QStringLiteral("key_ref"), keyRef);
    return row;
}

DriveBackupController::DriveBackupController(CaptureIndex *index,
                                           const QString &root,
                                           kvp::auth::ISecretStore &secrets)
    : m_index(index), m_root(root), m_secrets(secrets)
{
    load();
}

void DriveBackupController::setTransport(DriveTransport *transport)
{
    m_transport = transport;
}

bool DriveBackupController::connectTarget(const QString &scopeId,
                                        const QString &provider,
                                        const QString &accountId,
                                        const QString &folderId,
                                        const QString &token)
{
    // Google Drive and Google Photos are two different products
    // (product-spec 14.6): a photos account is refused as a destination.
    if (provider != QLatin1String("google_drive"))
        return false;
    if (scopeId.isEmpty() || token.isEmpty())
        return false;

    const QString tokenRef = tokenRefFor(scopeId);
    const kvp::Result<void> kept = m_secrets.setSecret(tokenRef, token);
    if (!kept.ok())
        return false;

    DriveBackupTarget target;
    target.scopeId = scopeId;
    target.provider = provider;
    target.accountId = accountId;
    target.folderId = folderId;
    target.tokenRef = tokenRef;
    m_targets.insert(scopeId, target);
    m_declined.remove(scopeId);
    save();
    return true;
}

void DriveBackupController::completeConsent(const QString &scopeId,
                                            const QString &accountId,
                                            const QString &folderId, bool ok)
{
    if (!ok || scopeId.isEmpty()) {
        // No consent: nothing stored. The offer's Connect control completed
        // with the traveler's no, and that is not a target and not a decline.
        emit backupChanged();
        return;
    }
    // The wire already minted and stored the token record for this scope; the
    // plan keeps only the reference. Consent is google_drive, never photos.
    DriveBackupTarget target;
    target.scopeId = scopeId;
    target.provider = QStringLiteral("google_drive");
    target.accountId = accountId;
    target.folderId = folderId;
    target.tokenRef = tokenRefFor(scopeId);
    m_targets.insert(scopeId, target);
    m_declined.remove(scopeId);
    save();
    emit backupChanged();
    // The account is saved as soon as the grant is. Folder lookup used to
    // sit in front of that, so Connect stayed up for the whole round trip
    // and a missed folder id still uploaded into the Drive root.
    if (folderId.isEmpty())
        return;
    refreshFree(scopeId);
    startPass(scopeId);
}

void DriveBackupController::noteGrantRevoked(const QString &scopeId)
{
    if (scopeId.isEmpty())
        return;
    const DriveBackupTarget gone = m_targets.take(scopeId);
    if (!gone.tokenRef.isEmpty())
        m_secrets.clearSecret(gone.tokenRef);
    m_freeCache.remove(scopeId);
    // Deliberately not declined: the traveler just needs to consent again.
    save();
    emit backupChanged();
}

QString DriveBackupController::resolveScope(const QString &scopeId) const
{
    if (!scopeId.isEmpty())
        return scopeId;
    if (m_targets.size() == 1) {
        const QString only = m_targets.keys().first();
        if (!m_declined.contains(only))
            return only;
    }
    return scopeId;
}

bool DriveBackupController::hasTarget(const QString &scopeId) const
{
    return m_targets.contains(resolveScope(scopeId));
}

DriveBackupTarget DriveBackupController::targetFor(const QString &scopeId) const
{
    return m_targets.value(resolveScope(scopeId));
}

void DriveBackupController::decline(const QString &scopeId)
{
    m_declined.insert(scopeId);
    const DriveBackupTarget gone = m_targets.take(scopeId);
    if (!gone.tokenRef.isEmpty())
        m_secrets.clearSecret(gone.tokenRef);
    save();
}

bool DriveBackupController::declined(const QString &scopeId) const
{
    return m_declined.contains(scopeId);
}

void DriveBackupController::save() const
{
    QJsonObject doc;
    for (auto it = m_targets.constBegin(); it != m_targets.constEnd(); ++it)
        doc.insert(it.key(), it.value().toJson());
    for (const QString &scopeId : m_declined)
        doc.insert(scopeId, QJsonObject{{QStringLiteral("declined"), true}});
    JsonFileStore::write(QDir(m_root).filePath(QStringLiteral("targets.json")), doc);
}

void DriveBackupController::load()
{
    m_targets.clear();
    m_declined.clear();
    QJsonObject doc;
    if (!JsonFileStore::read(QDir(m_root).filePath(QStringLiteral("targets.json")), &doc))
        return;
    for (auto it = doc.begin(); it != doc.end(); ++it) {
        const QString scopeId = it.key();
        if (scopeId.isEmpty())
            continue;
        const QJsonObject row = it.value().toObject();
        if (row.value(QStringLiteral("declined")).toBool(false)) {
            m_declined.insert(scopeId);
            continue;
        }
        DriveBackupTarget target;
        target.scopeId = scopeId;
        target.provider = row.value(QStringLiteral("provider")).toString();
        target.accountId = row.value(QStringLiteral("account_id")).toString();
        target.folderId = row.value(QStringLiteral("folder_id")).toString();
        target.tokenRef = row.value(QStringLiteral("token_ref")).toString();
        target.encrypt = row.value(QStringLiteral("encrypt")).toBool();
        target.keyRef = row.value(QStringLiteral("key_ref")).toString();
        m_targets.insert(scopeId, target);
    }
}

QVector<CaptureRecord> DriveBackupController::scopeRows(const QString &scopeId) const
{
    QVector<CaptureRecord> rows;
    const QVector<CaptureRecord> visible = m_index->listVisible();
    for (const CaptureRecord &row : visible) {
        if (row.scopeId == scopeId
            && row.source == QLatin1String("app_capture"))
            rows.append(row);
    }
    return rows;
}

DriveSpaceReport DriveBackupController::spaceReport(const QString &scopeId) const
{
    DriveSpaceReport report;
    qint64 needed = 0;
    const QVector<CaptureRecord> rows = scopeRows(scopeId);
    for (const CaptureRecord &row : rows) {
        if (row.backup != QLatin1String("uploaded"))
            needed += row.bytes;
    }
    report.neededBytes = needed;

    if (m_declined.contains(scopeId) || !m_targets.contains(scopeId))
        return report;

    // The report reads only the cache refreshFree filled. A scope never asked
    // for has no cached number, which is unknown space - and unknown space
    // decides nothing: fits stays false, nothing is blocked by it.
    const qint64 free = m_freeCache.value(scopeId, -1);
    report.freeBytes = free;
    if (free >= 0)
        report.fits = needed <= free;
    return report;
}

void DriveBackupController::refreshFree(const QString &scopeId)
{
    if (!m_transport || m_declined.contains(scopeId)
        || !m_targets.contains(scopeId)) {
        m_freeCache.insert(scopeId, -1);
        return;
    }
    const DriveBackupTarget target = m_targets.value(scopeId);
    const qint64 free = m_transport->freeBytes(target);
    m_freeCache.insert(scopeId, free);
}

qint64 DriveBackupController::queryFreeBytes(const QString &scopeId)
{
    refreshFree(scopeId);
    return m_freeCache.value(scopeId, -1);
}

void DriveBackupController::startPass(const QString &scopeId)
{
    const QString resolved = resolveScope(scopeId);
    if (m_declined.contains(resolved) || !m_targets.contains(resolved))
        return;

    const DriveBackupTarget target = m_targets.value(resolved);
    // One pass per scope, using the cached free answer - never freeBytes, which
    // the production wire keeps as the PR 1 stub. Unknown space blocks nothing.
    const qint64 free = queryFreeBytes(resolved);

    // The rows belong to the scope asked (an empty scope is the device's own
    // rows); the target resolves to the sole non-declined target.
    const QVector<CaptureRecord> rows = scopeRows(scopeId);
    for (const CaptureRecord &row : rows) {
        if (row.backup == QLatin1String("uploaded"))
            continue;
        if (free >= 0 && row.bytes > free) {
            m_index->setBackupState(row.id, QStringLiteral("pending_too_large"));
            continue;
        }
        const QString absolutePath = QDir(m_index->mediaRoot()).filePath(row.path);
        m_transport->putFileLater(
            target, row, absolutePath,
            [this, row](bool ok) {
                m_index->setBackupState(row.id,
                                        ok ? QStringLiteral("uploaded")
                                           : QStringLiteral("failed"));
            });
    }
    emit backupChanged();
}

QVector<CaptureRecord> DriveBackupController::drain(const QString &scopeId)
{
    QVector<CaptureRecord> rows = scopeRows(scopeId);

    // D26: a declined scope has no destination and never falls back to
    // another person's account. The same for a scope that never connected -
    // Brief 15 K13's base state, where every row stays local_only. Both are
    // the index's own state, which the plan does not rewrite.
    if (m_declined.contains(scopeId) || !m_targets.contains(scopeId))
        return rows;

    const DriveBackupTarget target = m_targets.value(scopeId);
    const qint64 free = m_transport ? m_transport->freeBytes(target) : -1;

    QVector<QPair<QString, QString>> decided;
    for (CaptureRecord &row : rows) {
        if (row.backup == QLatin1String("uploaded"))
            continue; // already offsite; a pass does not send it twice

        // Kelby's shortfall ruling (product-spec 14.6): a file that does not
        // fit the reported free space is pending_too_large and the phone keeps
        // it. Unknown space (negative) decides nothing.
        if (free >= 0 && row.bytes > free) {
            row.backup = QStringLiteral("pending_too_large");
            decided.append({row.id, row.backup});
            continue;
        }

        if (!m_transport) {
            row.backup = QStringLiteral("pending");
            decided.append({row.id, row.backup});
            continue;
        }

        // The bytes come from the file the index holds. The original stays the
        // original: the plan opens, reads, and never removes - a copy that
        // failed leaves the phone file exactly where it was.
        QFile file(QDir(m_index->mediaRoot()).filePath(row.path));
        QByteArray bytes;
        if (file.open(QIODevice::ReadOnly))
            bytes = file.readAll();
        const bool sent = !bytes.isEmpty() && m_transport->putFile(target, row, bytes);
        row.backup = sent ? QStringLiteral("uploaded") : QStringLiteral("failed");
        decided.append({row.id, row.backup});
    }

    // One write for the whole pass. A refused save is returned as failed and
    // the index keeps its prior value: nothing that a later run would read
    // back was changed, so the returned rows say so too.
    const int written = decided.isEmpty() ? 0 : m_index->setBackupStates(decided);
    if (written == 0 && !decided.isEmpty()) {
        for (CaptureRecord &row : rows) {
            for (const QPair<QString, QString> &pair : decided) {
                if (pair.first == row.id) {
                    row.backup = QStringLiteral("failed");
                    break;
                }
            }
        }
    }
    return rows;
}
