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

bool DriveBackupController::hasTarget(const QString &scopeId) const
{
    return m_targets.contains(scopeId);
}

DriveBackupTarget DriveBackupController::targetFor(const QString &scopeId) const
{
    return m_targets.value(scopeId);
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
    const DriveBackupTarget target = m_targets.value(scopeId);
    if (!m_transport)
        return report;

    // A negative answer means the space is unknown, and unknown space
    // decides nothing: fits stays false, and nothing is blocked by it.
    const qint64 free = m_transport->freeBytes(target);
    report.freeBytes = free;
    if (free >= 0)
        report.fits = needed <= free;
    return report;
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
