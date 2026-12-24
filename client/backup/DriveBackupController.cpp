#include "backup/DriveBackupController.h"
#include "backup/DriveTargetStore.h"
#include "backup/DriveUploadEngine.h"
#include "capture/DriveTransport.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QIODevice>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageAuthenticationCode>
#include <QPointer>
#include <QRandomGenerator>

namespace {

/// One backup_targets row per scope (unique index on scope), so the
/// reference is deterministic per scope and a reconnect replaces the stored
/// token rather than accumulating keys. It names a place in the secret
/// store; it is never the secret.
QString tokenRefFor(const QString &scopeId)
{
    return QStringLiteral("tripplanner.drive.token.%1").arg(scopeId);
}

QString keyRefFor(const QString &scopeId)
{
    return QStringLiteral("tripplanner.drive.key.%1").arg(scopeId);
}

const QByteArray kEncMagic = QByteArrayLiteral("TPENC1");
constexpr int kNonceLen = 16;
constexpr int kTagLen = 32;

QByteArray deriveSubkey(const QByteArray &masterKey, const QByteArray &label)
{
    return QMessageAuthenticationCode::hash(label, masterKey, QCryptographicHash::Sha256);
}

QByteArray xorKeystream(const QByteArray &encKey, const QByteArray &nonce, const QByteArray &input)
{
    QByteArray out(input.size(), Qt::Uninitialized);
    int offset = 0;
    quint64 counter = 0;
    while (offset < input.size()) {
        QByteArray blockIn = nonce;
        for (int b = 0; b < 8; ++b)
            blockIn.append(char((counter >> (b * 8)) & 0xFF));
        const QByteArray stream =
            QMessageAuthenticationCode::hash(blockIn, encKey, QCryptographicHash::Sha256);
        const int chunk = qMin(int(stream.size()), int(input.size()) - offset);
        for (int i = 0; i < chunk; ++i)
            out[offset + i] = char(uchar(input.at(offset + i)) ^ uchar(stream.at(i)));
        offset += chunk;
        ++counter;
    }
    return out;
}

bool constantTimeEquals(const QByteArray &a, const QByteArray &b)
{
    if (a.size() != b.size())
        return false;
    uchar diff = 0;
    for (int i = 0; i < a.size(); ++i)
        diff |= uchar(a.at(i)) ^ uchar(b.at(i));
    return diff == 0;
}

} // namespace

// The client fallback for the wire's putFileLater: open the path, read the
// bytes, hand them to the sync putFile, and run done before returning. This is
// what a plan with no wire (or a fake wire) runs, so the pass works without
// reaching for Qt Network - which the client tree refuses.
void DriveTransport::queryFreeBytesAsync(const DriveBackupTarget &target,
                                         const std::function<void(qint64)> &done)
{
    const qint64 free = freeBytes(target);
    if (done)
        done(free);
}

void DriveTransport::putFileLater(const DriveBackupTarget &target,
                                  const CaptureRecord &row,
                                  const QString &absolutePath,
                                  const std::function<void(bool)> &done)
{
    if (target.folderId.trimmed().isEmpty()) {
        if (done)
            done(false);
        return;
    }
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

void DriveTransport::putManifestLater(const DriveBackupTarget &target,
                                      const QByteArray &manifestBytes,
                                      const std::function<void(bool)> &done)
{
    const bool ok = !target.folderId.trimmed().isEmpty() && !manifestBytes.isEmpty();
    if (done)
        done(ok);
}

bool DriveTransport::listRemoteItems(const DriveBackupTarget &, QSet<QString> *)
{
    return false;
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
    : m_index(index), m_secrets(secrets), m_store(root)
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
    m_store.save(m_targets, m_declined);
}

void DriveBackupController::load()
{
    m_store.load(&m_targets, &m_declined);
}

QVector<CaptureRecord> DriveBackupController::scopeRows(const QString &scopeId) const
{
    QVector<CaptureRecord> rows;
    const QVector<CaptureRecord> visible = m_index->listVisible();
    for (const CaptureRecord &row : visible) {
        if (row.scopeId == scopeId)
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
    const qint64 syncFree = m_transport->freeBytes(target);
    if (syncFree >= 0) {
        m_freeCache.insert(scopeId, syncFree);
        return;
    }
    if (!m_freeCache.contains(scopeId))
        m_freeCache.insert(scopeId, -1);
    QPointer<DriveBackupController> self(this);
    m_transport->queryFreeBytesAsync(target, [self, scopeId](qint64 asyncFree) {
        if (!self)
            return;
        if (self->m_freeCache.value(scopeId, -1) != asyncFree) {
            self->m_freeCache.insert(scopeId, asyncFree);
            emit self->backupChanged();
        }
    });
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
    // Refuse to upload if folderId is empty so captures never spill into the
    // user's Google Drive root directory.
    if (target.folderId.trimmed().isEmpty() || !m_transport)
        return;

    // One pass per scope, using the cached free answer - never freeBytes, which
    // the production wire keeps as the PR 1 stub. Unknown space blocks nothing.
    const qint64 free = queryFreeBytes(resolved);

    // An empty ask resolves to the sole target. Rows are stamped with that
    // scope id, so the lookup has to use the resolved id.
    const QVector<CaptureRecord> rows = scopeRows(resolved);
    for (const CaptureRecord &row : rows) {
        const DriveUploadEngine::Step step = DriveUploadEngine::plan(row, free);
        if (step == DriveUploadEngine::Step::SkipUploaded)
            continue;
        if (step == DriveUploadEngine::Step::TooLarge) {
            m_index->setBackupState(row.id, QStringLiteral("pending_too_large"));
            continue;
        }
        QString uploadPath = QDir(m_index->mediaRoot()).filePath(row.path);
        QString stagedEncPath;
        if (target.encrypt) {
            QFile plainFile(uploadPath);
            if (!plainFile.open(QIODevice::ReadOnly)) {
                m_index->setBackupState(row.id, QStringLiteral("failed"));
                continue;
            }
            const QByteArray cipher = encryptPayload(resolved, plainFile.readAll());
            plainFile.close();
            if (cipher.isEmpty()) {
                m_index->setBackupState(row.id, QStringLiteral("failed"));
                continue;
            }
            const QString stageDir = QDir(m_index->mediaRoot()).filePath(QStringLiteral(".backup_enc"));
            QDir().mkpath(stageDir);
            stagedEncPath = QDir(stageDir).filePath(row.id + QStringLiteral(".tpenc"));
            QFile encFile(stagedEncPath);
            if (!encFile.open(QIODevice::WriteOnly | QIODevice::Truncate)
                || encFile.write(cipher) != cipher.size()) {
                m_index->setBackupState(row.id, QStringLiteral("failed"));
                continue;
            }
            encFile.close();
            uploadPath = stagedEncPath;
        }
        QPointer<DriveBackupController> self(this);
        const QString recordId = row.id;
        m_transport->putFileLater(
            target, row, uploadPath,
            [self, recordId, stagedEncPath](bool ok) {
                if (!stagedEncPath.isEmpty())
                    QFile::remove(stagedEncPath);
                if (!self || !self->m_index)
                    return;
                self->m_index->setBackupState(recordId,
                                              ok ? QStringLiteral("uploaded")
                                                 : QStringLiteral("failed"));
                emit self->backupChanged();
            });
    }
    enqueueManifestForScope(resolved, target);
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
    if (target.folderId.trimmed().isEmpty())
        return rows;
    const qint64 free = m_transport ? m_transport->freeBytes(target) : -1;

    QVector<QPair<QString, QString>> decided;
    for (CaptureRecord &row : rows) {
        const DriveUploadEngine::Step step = DriveUploadEngine::plan(row, free);
        if (step == DriveUploadEngine::Step::SkipUploaded)
            continue; // already offsite; a pass does not send it twice

        // Kelby's shortfall ruling (product-spec 14.6): a file that does not
        // fit the reported free space is pending_too_large and the phone keeps
        // it. Unknown space (negative) decides nothing.
        if (step == DriveUploadEngine::Step::TooLarge) {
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
        if (!bytes.isEmpty() && target.encrypt)
            bytes = encryptPayload(scopeId, bytes);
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
    } else if (m_transport) {
        enqueueManifestForScope(scopeId, target);
    }
    return rows;
}

bool DriveBackupController::setEncryptionEnabled(const QString &scopeId, bool enabled)
{
    const QString resolved = resolveScope(scopeId);
    if (resolved.isEmpty() || !m_targets.contains(resolved))
        return false;

    DriveBackupTarget target = m_targets.value(resolved);
    if (!enabled) {
        target.encrypt = false;
        target.keyRef.clear();
        m_targets.insert(resolved, target);
        save();
        emit backupChanged();
        return true;
    }

    const QString ref = target.keyRef.isEmpty() ? keyRefFor(resolved) : target.keyRef;
    const auto existing = m_secrets.secret(ref);
    if (!existing.ok() || existing.value().isEmpty()) {
        QByteArray rawKey(32, Qt::Uninitialized);
        for (int i = 0; i < 32; ++i)
            rawKey[i] = char(QRandomGenerator::system()->generate() & 0xFF);
        const QString hexKey = QString::fromLatin1(rawKey.toHex());
        if (!m_secrets.setSecret(ref, hexKey).ok())
            return false;
    }
    target.encrypt = true;
    target.keyRef = ref;
    m_targets.insert(resolved, target);
    save();
    emit backupChanged();
    return true;
}

bool DriveBackupController::encryptionEnabled(const QString &scopeId) const
{
    return targetFor(scopeId).encrypt;
}

QByteArray DriveBackupController::encryptPayload(const QString &scopeId,
                                                 const QByteArray &plaintext) const
{
    const QString resolved = resolveScope(scopeId);
    if (resolved.isEmpty() || !m_targets.contains(resolved))
        return {};
    const DriveBackupTarget target = m_targets.value(resolved);
    if (!target.encrypt || target.keyRef.isEmpty())
        return plaintext;
    const auto secretRes = m_secrets.secret(target.keyRef);
    if (!secretRes.ok())
        return {};
    const QByteArray masterKey = QByteArray::fromHex(secretRes.value().toLatin1());
    if (masterKey.size() != 32)
        return {};

    QByteArray nonce(kNonceLen, Qt::Uninitialized);
    for (int i = 0; i < kNonceLen; ++i)
        nonce[i] = char(QRandomGenerator::system()->generate() & 0xFF);

    const QByteArray encKey = deriveSubkey(masterKey, QByteArrayLiteral("enc"));
    const QByteArray macKey = deriveSubkey(masterKey, QByteArrayLiteral("mac"));
    const QByteArray body = xorKeystream(encKey, nonce, plaintext);

    QByteArray headerAndBody = kEncMagic;
    headerAndBody += nonce;
    headerAndBody += body;
    const QByteArray tag =
        QMessageAuthenticationCode::hash(headerAndBody, macKey, QCryptographicHash::Sha256);
    return headerAndBody + tag;
}

QByteArray DriveBackupController::decryptPayload(const QString &scopeId,
                                                 const QByteArray &ciphertext,
                                                 bool *ok) const
{
    if (ok)
        *ok = false;
    const QString resolved = resolveScope(scopeId);
    if (resolved.isEmpty() || !m_targets.contains(resolved))
        return {};
    const DriveBackupTarget target = m_targets.value(resolved);
    if (target.keyRef.isEmpty())
        return {};
    const int minSize = int(kEncMagic.size()) + kNonceLen + kTagLen;
    if (ciphertext.size() < minSize || !ciphertext.startsWith(kEncMagic))
        return {};

    const auto secretRes = m_secrets.secret(target.keyRef);
    if (!secretRes.ok())
        return {};
    const QByteArray masterKey = QByteArray::fromHex(secretRes.value().toLatin1());
    if (masterKey.size() != 32)
        return {};

    const QByteArray headerAndBody = ciphertext.left(ciphertext.size() - kTagLen);
    const QByteArray actualTag = ciphertext.right(kTagLen);
    const QByteArray macKey = deriveSubkey(masterKey, QByteArrayLiteral("mac"));
    const QByteArray expectedTag =
        QMessageAuthenticationCode::hash(headerAndBody, macKey, QCryptographicHash::Sha256);
    if (!constantTimeEquals(actualTag, expectedTag))
        return {};

    const QByteArray nonce = ciphertext.mid(kEncMagic.size(), kNonceLen);
    const QByteArray body = ciphertext.mid(kEncMagic.size() + kNonceLen,
                                           ciphertext.size() - minSize);
    const QByteArray encKey = deriveSubkey(masterKey, QByteArrayLiteral("enc"));
    if (ok)
        *ok = true;
    return xorKeystream(encKey, nonce, body);
}

QByteArray DriveBackupController::buildSanitizedManifest(const QString &scopeId) const
{
    const QString resolved = resolveScope(scopeId);
    QJsonObject doc;
    doc.insert(QStringLiteral("version"), 1);
    doc.insert(QStringLiteral("scope_id"), resolved);
    QJsonArray entries;
    if (m_index && !resolved.isEmpty()) {
        for (const CaptureRecord &row : scopeRows(resolved)) {
            if (row.reviewState == QLatin1String("trash"))
                continue;
            QJsonObject item;
            item.insert(QStringLiteral("id"), row.id);
            item.insert(QStringLiteral("kind"), row.kind);
            item.insert(QStringLiteral("path"), row.path);
            if (!row.poster.isEmpty())
                item.insert(QStringLiteral("poster"), row.poster);
            item.insert(QStringLiteral("duration_ms"), row.durationMs);
            item.insert(QStringLiteral("sha256"), row.sha256);
            item.insert(QStringLiteral("bytes"), row.bytes);
            item.insert(QStringLiteral("mime"), row.mime);
            item.insert(QStringLiteral("wall_at"), row.wallAt);
            item.insert(QStringLiteral("ship_at"), row.shipAt);
            item.insert(QStringLiteral("day_date"), row.dayDate);
            item.insert(QStringLiteral("caption"), row.caption);
            item.insert(QStringLiteral("transcript"), row.transcript);
            item.insert(QStringLiteral("place_name"), row.placeName);
            if (row.coords.has_value()) {
                QJsonObject c;
                c.insert(QStringLiteral("lat"), row.coords->lat);
                c.insert(QStringLiteral("lon"), row.coords->lon);
                item.insert(QStringLiteral("coords"), c);
            }
            entries.append(item);
        }
    }
    doc.insert(QStringLiteral("entries"), entries);
    return QJsonDocument(doc).toJson(QJsonDocument::Compact);
}

QByteArray DriveBackupController::lastManifestBytes(const QString &scopeId) const
{
    return m_lastManifests.value(resolveScope(scopeId));
}

void DriveBackupController::enqueueManifestForScope(const QString &resolvedScope,
                                                    const DriveBackupTarget &target)
{
    if (!m_transport || resolvedScope.isEmpty() || target.folderId.trimmed().isEmpty())
        return;
    QByteArray manifest = buildSanitizedManifest(resolvedScope);
    if (manifest.isEmpty())
        return;
    if (target.encrypt)
        manifest = encryptPayload(resolvedScope, manifest);
    if (manifest.isEmpty())
        return;
    m_lastManifests.insert(resolvedScope, manifest);
    m_transport->putManifestLater(target, manifest, [](bool) {});
}

DriveRestoreReport DriveBackupController::verifyRestore(const QString &scopeId) const
{
    DriveRestoreReport report;
    const QString resolved = resolveScope(scopeId);
    if (resolved.isEmpty() || m_declined.contains(resolved) || !m_targets.contains(resolved))
        return report;

    const DriveBackupTarget target = m_targets.value(resolved);
    if (target.folderId.trimmed().isEmpty())
        return report;

    const QVector<CaptureRecord> rows = scopeRows(resolved);
    report.expectedFiles = rows.size();

    QSet<QString> remoteIds;
    if (m_transport && m_transport->listRemoteItems(target, &remoteIds)) {
        report.manifestPresent = remoteIds.contains(QStringLiteral("index.json"));
        for (const CaptureRecord &row : rows) {
            if (remoteIds.contains(row.id) || remoteIds.contains(row.path))
                ++report.verifiedFiles;
            else
                report.missingIds.append(row.id);
        }
        report.ok = report.manifestPresent && report.missingIds.isEmpty();
        return report;
    }

    report.manifestPresent = m_lastManifests.contains(resolved) || rows.isEmpty();
    for (const CaptureRecord &row : rows) {
        if (row.backup == QLatin1String("uploaded"))
            ++report.verifiedFiles;
        else
            report.missingIds.append(row.id);
    }
    report.ok = report.manifestPresent && report.missingIds.isEmpty();
    return report;
}

bool DriveBackupController::verifyRestoreOk(const QString &scopeId) const
{
    return verifyRestore(scopeId).ok;
}
