#include "memories/MemoriesBackupVM.h"
#include "memories/MemoriesViewModel.h"
#include <QLocale>
#include <QPointer>

QString MemoriesBackupVM::connectDriveLabel() const
{
    return QStringLiteral("Connect Google Drive");
}

QString MemoriesBackupVM::notNowLabel() const
{
    return QStringLiteral("Not now");
}

QString MemoriesBackupVM::noOffPhoneCopyLine() const
{
    // Product-spec 14.6, at rest and after a decline: until this traveler's
    // own Drive is connected there is no off-phone copy. The screen paints it
    // only while that is true, so the sentence never outlives its truth.
    return QStringLiteral("No copy off this phone yet");
}

bool MemoriesBackupVM::driveConnected() const
{
    return m_owner.m_drive && !m_owner.m_scopeName.isEmpty() && m_owner.m_drive->hasTarget(m_owner.m_scopeName);
}

QString MemoriesBackupVM::driveSpaceLine() const
{
    // The space report is a fact a traveler reads, never a gate (app-spec
    // 3.5). The line paints whatever the numbers are - a shortfall included -
    // and nothing about taking a photo or a video reads it first. Unknown
    // free space is reported as what it is: what is still to send, and no
    // number on the other side.
    if (!driveConnected())
        return {};
    const DriveSpaceReport report = m_owner.m_drive->spaceReport(m_owner.m_scopeName);
    const QString needed = QLocale().formattedDataSize(
        report.neededBytes, 1, QLocale::DataSizeSIFormat);
    if (report.freeBytes < 0)
        return QStringLiteral("%1 to back up").arg(needed);
    return QStringLiteral("%1 to back up \u00B7 %2 free")
        .arg(needed,
             QLocale().formattedDataSize(report.freeBytes, 1,
                                         QLocale::DataSizeSIFormat));
}

void MemoriesBackupVM::setDriveBackup(DriveBackupController *backup)
{
    if (m_owner.m_drive == backup)
        return;
    m_owner.m_drive = backup;
    if (backup) {
        // The controller's own signal forwards as this ViewModel's driveChanged:
        // a pass, a consent, or a revoked grant all repaint the offer.
        connect(backup, &DriveBackupController::backupChanged,
                &m_owner, &MemoriesViewModel::driveChanged);
        connect(backup, &DriveBackupController::backupChanged,
                &m_owner, [this] { m_owner.m_studio.syncPurge(); });
    }
    emit m_owner.driveChanged();
    m_owner.m_studio.syncPurge();
}

void MemoriesBackupVM::setDriveSignIn(DriveSignIn *signIn)
{
    m_owner.m_driveSignIn = signIn;
}

void MemoriesBackupVM::connectDrive()
{
    if (!m_owner.m_driveSignIn || m_owner.m_scopeName.isEmpty())
        return;
    const QString scopeId = m_owner.m_scopeName;
    QPointer<MemoriesViewModel> guard(&m_owner);
    m_owner.m_driveSignIn->startSignIn(scopeId,
                               [guard, scopeId](const QString &accountId,
                                                const QString &folderId,
                                                bool ok) {
        // The completion carries no token and the plan's connect is no longer
        // called here: consent is the wire's to have completed, and the one
        // thing this lambda does is hand the plan the finished consent.
        if (guard && guard->m_drive)
            guard->m_drive->completeConsent(scopeId, accountId, folderId, ok);
        if (guard) {
            emit guard->driveChanged();
            guard->m_studio.syncPurge();
        }
    });
}

void MemoriesBackupVM::notNow()
{
    if (!m_owner.m_drive || m_owner.m_scopeName.isEmpty())
        return;
    m_owner.m_drive->decline(m_owner.m_scopeName);
    emit m_owner.driveChanged();
    m_owner.m_studio.syncPurge();
}
