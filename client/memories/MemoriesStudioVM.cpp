#include "memories/MemoriesStudioVM.h"
#include "memories/MemoriesViewModel.h"

#include "AppPaths.h"
#include "ITripRepository.h"

#include <QDir>
#include <QUrl>
#include <QVariantMap>

#include <algorithm>

MemoriesStudioVM::MemoriesStudioVM(MemoriesViewModel &owner)
    : QObject(nullptr)
    , m_owner(owner)
{
}

void MemoriesStudioVM::setStorageDir(const QString &dir)
{
    m_storageDir = dir.trimmed();
    syncAll();
}

QString MemoriesStudioVM::effectiveStorageDir() const
{
    if (!m_storageDir.isEmpty())
        return m_storageDir;
    if (m_owner.m_index && !m_owner.m_index->mediaRoot().isEmpty())
        return m_owner.m_index->mediaRoot();
    return {};
}

void MemoriesStudioVM::ensureStorageSynced()
{
    const QString root = effectiveStorageDir();
    m_journal.setStorageRoot(root);
    m_albums.setStorageRoot(root);
    m_retro.setStorageRoot(root);
}

void MemoriesStudioVM::syncAll()
{
    ensureStorageSynced();
    syncJournal();
    syncAlbums();
    syncPurge();
    syncRetro();
}

QString MemoriesStudioVM::journalDayHeading() const
{
    return m_journalDay.isEmpty() ? QString() : m_owner.dayHeading(m_journalDay);
}

QAbstractItemModel *MemoriesStudioVM::journalCaptures() const
{
    return const_cast<MemoryListModel *>(&m_owner.m_journalCaptures);
}

void MemoriesStudioVM::syncJournal()
{
    ensureStorageSynced();
    QSet<QString> daySet;
    if (m_owner.m_repo) {
        for (const DayRow &dr : m_owner.m_repo->days()) {
            if (dr.date.isValid())
                daySet.insert(dr.date.toString(Qt::ISODate));
        }
    }
    if (m_owner.m_index) {
        for (const CaptureRecord &rec : m_owner.m_index->listVisible()) {
            if (!rec.dayDate.trimmed().isEmpty())
                daySet.insert(rec.dayDate.trimmed());
        }
    }
    for (const JournalEntry &je : m_journal.allEntries()) {
        if (!je.dayDate.isEmpty())
            daySet.insert(je.dayDate);
    }

    m_journalDays = daySet.values();
    m_journalDays.sort();
    if ((m_journalDay.isEmpty() || !m_journalDays.contains(m_journalDay))
        && !m_journalDays.isEmpty()) {
        m_journalDay = m_journalDays.first();
    }

    m_journalOccasions.clear();
    if (!m_journalDay.isEmpty() && m_owner.m_repo) {
        const QDate targetDate = QDate::fromString(m_journalDay, Qt::ISODate);
        QVector<Occasion> occs;
        for (const TripData &td : m_owner.m_repo->snapshot().days) {
            if (td.date == targetDate)
                occs = td.occasions;
        }
        if (occs.isEmpty())
            occs = m_owner.m_repo->occasions();
        int idx = 0;
        for (const Occasion &occ : occs) {
            QVariantMap m;
            const QString occId = occ.id.trimmed().isEmpty()
                ? (QStringLiteral("occ_") + QString::number(++idx) + QLatin1Char('_') + occ.name.simplified())
                : occ.id.trimmed();
            m.insert(QStringLiteral("id"), occId);
            m.insert(QStringLiteral("name"), occ.name);
            m.insert(QStringLiteral("time"), occ.time);
            m_journalOccasions.append(m);
        }
    }

    if (!m_journalDay.isEmpty()) {
        const QString saved = m_journal.journalTextForDay(m_journalDay);
        m_journalText = saved.isEmpty()
            ? m_journal.composeDraft(m_journalDay, m_owner.m_repo, m_owner.m_index)
            : saved;
        m_journalClockLine = m_journal
                                 .clockStatusForDay(m_journalDay, m_owner.m_repo, m_owner.m_index)
                                 .summaryLine;
    } else {
        m_journalText.clear();
        m_journalClockLine.clear();
    }

    QVector<MemoryRowView> captureRows;
    if (m_owner.m_index && !m_journalDay.isEmpty()) {
        for (const CaptureRecord &rec : m_owner.m_index->listVisible()) {
            if (rec.dayDate != m_journalDay)
                continue;
            MemoryRowView row;
            row.id = rec.id;
            row.kind = rec.kind;
            row.fileUrl = m_owner.m_copy.fileUrlOf(rec);
            row.poster = rec.kind == QLatin1String("photo")
                ? row.fileUrl
                : m_owner.m_copy.posterUrlOf(rec);
            row.caption = rec.caption.isEmpty()
                ? m_owner.m_copy.kindLabelOf(rec.kind)
                : rec.caption;
            row.dayDate = rec.dayDate;
            row.kindLabel = m_owner.m_copy.kindLabelOf(rec.kind);
            row.reasonLine = m_journal.occasionForMemory(rec.id);
            captureRows.append(row);
        }
    }
    m_owner.m_journalCaptures.setRows(captureRows);
    emit m_owner.journalChanged();
}

void MemoriesStudioVM::selectJournalDay(const QString &dayDate)
{
    const QString iso = dayDate.trimmed();
    if (iso.isEmpty() || iso == m_journalDay)
        return;
    m_journalDay = iso;
    m_journalStatusLine.clear();
    syncJournal();
}

QString MemoriesStudioVM::draftJournalForDay(const QString &dayDate)
{
    ensureStorageSynced();
    const QString target = dayDate.trimmed().isEmpty() ? m_journalDay : dayDate.trimmed();
    if (target.isEmpty())
        return {};
    m_journalDay = target;
    const QString drafted = m_journal.draftJournalForDay(target, m_owner.m_repo, m_owner.m_index);
    m_journalStatusLine = QStringLiteral("Draft ready");
    syncJournal();
    syncRetro();
    return drafted;
}

bool MemoriesStudioVM::saveJournalForDay(const QString &dayDate, const QString &text)
{
    ensureStorageSynced();
    const QString target = dayDate.trimmed().isEmpty() ? m_journalDay : dayDate.trimmed();
    if (target.isEmpty())
        return false;
    m_journalDay = target;
    const bool ok = m_journal.saveJournalForDay(target, text);
    if (ok) {
        m_journalStatusLine = QStringLiteral("Saved entry");
        syncJournal();
        syncRetro();
    }
    return ok;
}

bool MemoriesStudioVM::attachMemoryToOccasion(const QString &captureId, const QString &occasionId)
{
    ensureStorageSynced();
    if (!m_journal.attachMemoryToOccasion(captureId, occasionId))
        return false;
    m_journalStatusLine = occasionId.trimmed().isEmpty()
        ? QStringLiteral("Cleared occasion link")
        : (QStringLiteral("Linked to ") + occasionId.trimmed());
    syncJournal();
    return true;
}

QString MemoriesStudioVM::occasionForMemory(const QString &captureId) const
{
    return m_journal.occasionForMemory(captureId);
}

QString MemoriesStudioVM::adjustDayClockOffset(const QString &dayDate, int deltaMinutes)
{
    ensureStorageSynced();
    const QString target = dayDate.trimmed().isEmpty() ? m_journalDay : dayDate.trimmed();
    if (target.isEmpty())
        return {};
    m_journalDay = target;
    const DayClockStatus updated =
        m_journal.adjustDayClockOffset(target, deltaMinutes, m_owner.m_repo, m_owner.m_index);
    m_journalClockLine = updated.summaryLine;
    m_journalStatusLine = QStringLiteral("Adjusted day clock");
    syncJournal();
    return updated.summaryLine;
}

QString MemoriesStudioVM::unbackedScopeWarningLine() const
{
    if (MediaPurgeService::isScopeBackedUp(m_owner.m_drive, m_owner.m_scopeName))
        return {};
    return MediaPurgeService::unbackedWarningText();
}

QAbstractItemModel *MemoriesStudioVM::purgeCandidates() const
{
    return const_cast<MemoryListModel *>(&m_owner.m_purgeCandidates);
}

void MemoriesStudioVM::syncPurge()
{
    ensureStorageSynced();
    const PurgePlan plan = m_purge.buildPlan(m_owner.m_index,
                                             m_albums.allLockedCaptureIds(),
                                             m_owner.m_drive,
                                             m_owner.m_scopeName,
                                             m_purgeDayFilter,
                                             m_purgeOverrideUnbacked);
    m_purgeWithheld = plan.withheldForUnbackedScope;

    QStringList allProposed;
    for (const PurgeCandidate &cand : plan.candidates)
        allProposed.append(cand.captureId);

    if (!m_purgeSelectionTouched) {
        m_purgeApprovedIds = allProposed;
    } else {
        for (int i = m_purgeApprovedIds.size() - 1; i >= 0; --i) {
            if (!allProposed.contains(m_purgeApprovedIds.at(i)))
                m_purgeApprovedIds.removeAt(i);
        }
    }

    QVector<MemoryRowView> rows;
    if (m_owner.m_index) {
        for (const PurgeCandidate &cand : plan.candidates) {
            const CaptureRecord rec = m_owner.m_index->get(cand.captureId);
            MemoryRowView row;
            row.id = cand.captureId;
            row.kind = cand.kind;
            row.fileUrl = m_owner.m_copy.fileUrlOf(rec);
            row.poster = rec.kind == QLatin1String("photo")
                ? row.fileUrl
                : m_owner.m_copy.posterUrlOf(rec);
            row.caption = rec.caption.isEmpty() ? cand.captureId : rec.caption;
            row.dayDate = cand.dayDate;
            row.kindLabel = m_owner.m_copy.kindLabelOf(cand.kind);
            row.reasonLine = cand.reason;
            row.preselected = m_purgeApprovedIds.contains(cand.captureId);
            rows.append(row);
        }
    }
    m_owner.m_purgeCandidates.setRows(rows);
    if (m_purgeWithheld) {
        m_purgeSummaryLine = plan.warningLine;
    } else {
        m_purgeSummaryLine = MediaPurgeService::formatSummary(plan.reviewedCount,
                                                              plan.proposedCount,
                                                              plan.keptCount,
                                                              plan.proposedBytes);
    }
    emit m_owner.purgeChanged();
}

void MemoriesStudioVM::runPurgePass(const QString &dayDate, bool overrideUnbacked)
{
    m_purgeDayFilter = dayDate.trimmed();
    m_purgeOverrideUnbacked = overrideUnbacked;
    m_purgeSelectionTouched = false;
    syncPurge();
}

void MemoriesStudioVM::togglePurgeCandidate(const QString &captureId)
{
    const QString cid = captureId.trimmed();
    if (cid.isEmpty())
        return;
    m_purgeSelectionTouched = true;
    if (m_purgeApprovedIds.contains(cid))
        m_purgeApprovedIds.removeAll(cid);
    else
        m_purgeApprovedIds.append(cid);
    syncPurge();
}

QString MemoriesStudioVM::executePurge(bool overrideUnbacked)
{
    ensureStorageSynced();
    const bool allowOverride = overrideUnbacked || m_purgeOverrideUnbacked;
    if (allowOverride && !m_purgeOverrideUnbacked) {
        m_purgeOverrideUnbacked = true;
        m_purgeSelectionTouched = false;
        syncPurge();
    }

    const PurgeExecutionResult res = m_purge.executePurge(m_owner.m_index,
                                                          m_albums.allLockedCaptureIds(),
                                                          m_owner.m_drive,
                                                          m_owner.m_scopeName,
                                                          m_purgeApprovedIds,
                                                          m_purgeDayFilter,
                                                          allowOverride);
    m_purgeWithheld = res.withheldForUnbackedScope;
    const QString finishedSummary = res.summaryLine;
    m_purgeSelectionTouched = false;
    if (res.executed)
        m_owner.m_list.rebuild();
    m_purgeSummaryLine = finishedSummary;
    emit m_owner.purgeChanged();
    return finishedSummary;
}

QAbstractItemModel *MemoriesStudioVM::activeAlbumItems() const
{
    return const_cast<MemoryListModel *>(&m_owner.m_activeAlbumItems);
}

void MemoriesStudioVM::syncAlbums()
{
    ensureStorageSynced();
    const QVector<AlbumRecord> all = m_albums.listAlbums();
    m_albumsList.clear();

    bool activeFound = false;
    for (const AlbumRecord &rec : all) {
        if (rec.id == m_activeAlbumId)
            activeFound = true;
        QVariantMap m;
        m.insert(QStringLiteral("id"), rec.id);
        m.insert(QStringLiteral("title"), rec.title);
        m.insert(QStringLiteral("subtitle"), rec.subtitle);
        m.insert(QStringLiteral("audience"), rec.audience);
        m.insert(QStringLiteral("itemCount"), rec.itemIds.size());
        m.insert(QStringLiteral("targetLength"), rec.targetLength);
        m.insert(QStringLiteral("webRevoked"), rec.webRevoked);
        m_albumsList.append(m);
    }
    if (!activeFound)
        m_activeAlbumId = all.isEmpty() ? QString() : all.first().id;

    m_activeAlbumChapters.clear();
    QVector<MemoryRowView> itemRows;
    if (!m_activeAlbumId.isEmpty()) {
        const AlbumRecord active = m_albums.getAlbum(m_activeAlbumId);
        m_activeAlbumTargetLength = active.targetLength;
        m_activeAlbumTitleLine = active.title + QStringLiteral(" \u00B7 ") + active.audience;
        m_albumTargetLine = QStringLiteral("Target %1 items \u00B7 %2 placed")
            .arg(active.targetLength)
            .arg(active.itemIds.size());

        for (const AlbumChapter &ch : active.chapters) {
            QVariantMap cm;
            cm.insert(QStringLiteral("dayDate"), ch.dayDate);
            cm.insert(QStringLiteral("title"), ch.title);
            cm.insert(QStringLiteral("narrative"), ch.narrative);
            m_activeAlbumChapters.append(cm);
        }

        if (m_owner.m_index) {
            for (const QString &cid : active.itemIds) {
                const CaptureRecord rec = m_owner.m_index->get(cid);
                if (!AlbumExportService::isEligibleForAudience(rec, active.audience))
                    continue;
                MemoryRowView row;
                row.id = rec.id;
                row.kind = rec.kind;
                row.fileUrl = m_owner.m_copy.fileUrlOf(rec);
                row.poster = rec.kind == QLatin1String("photo")
                    ? row.fileUrl
                    : m_owner.m_copy.posterUrlOf(rec);
                row.caption = rec.caption.isEmpty() ? rec.id : rec.caption;
                row.dayDate = rec.dayDate;
                row.kindLabel = m_owner.m_copy.kindLabelOf(rec.kind);
                row.preselected = (rec.id == active.heroCaptureId);
                QStringList notes;
                if (row.preselected)
                    notes.append(QStringLiteral("Hero"));
                if (active.clipTrims.contains(rec.id)) {
                    const ClipTrim tr = active.clipTrims.value(rec.id);
                    notes.append(QStringLiteral("Trim %1s-%2s")
                                     .arg(tr.startMs / 1000)
                                     .arg(tr.endMs / 1000));
                }
                row.reasonLine = notes.join(QStringLiteral(" \u00B7 "));
                itemRows.append(row);
            }
        }

        const QVector<LowDpiWarning> warnings =
            m_albums.lowDpiWarnings(m_activeAlbumId, m_selectedPrintVendor, m_owner.m_index);
        if (warnings.isEmpty()) {
            m_albumDpiWarningLine.clear();
        } else {
            m_albumDpiWarningLine = QStringLiteral("%1 photo(s) below 300 DPI for %2")
                .arg(warnings.size())
                .arg(m_selectedPrintVendor);
        }
    } else {
        m_activeAlbumTargetLength = 30;
        m_activeAlbumTitleLine.clear();
        m_albumTargetLine.clear();
        m_albumDpiWarningLine.clear();
    }

    m_owner.m_activeAlbumItems.setRows(itemRows);
    emit m_owner.albumsChanged();
}

QString MemoriesStudioVM::createAlbum(const QString &title,
                                      const QString &audience,
                                      const QString &subtitle)
{
    ensureStorageSynced();
    const QString cleanTitle = title.trimmed().isEmpty()
        ? (QStringLiteral("Trip Album (") + audience.trimmed() + QLatin1Char(')'))
        : title.trimmed();
    const QString id = m_albums.createAlbum(cleanTitle, audience, subtitle);
    if (!id.isEmpty()) {
        m_activeAlbumId = id;
        m_albumExportStatusLine = QStringLiteral("Created album");
        syncAlbums();
        syncPurge();
    }
    return id;
}

bool MemoriesStudioVM::selectAlbum(const QString &albumId)
{
    ensureStorageSynced();
    if (m_albums.getAlbum(albumId).id.isEmpty())
        return false;
    m_activeAlbumId = albumId;
    m_albumExportStatusLine.clear();
    syncAlbums();
    return true;
}

bool MemoriesStudioVM::deleteAlbum(const QString &albumId)
{
    ensureStorageSynced();
    if (!m_albums.deleteAlbum(albumId))
        return false;
    if (m_activeAlbumId == albumId)
        m_activeAlbumId.clear();
    syncAlbums();
    syncPurge();
    return true;
}

bool MemoriesStudioVM::setAlbumTargetLength(const QString &albumId, int targetLength)
{
    ensureStorageSynced();
    const QString target = albumId.trimmed().isEmpty() ? m_activeAlbumId : albumId.trimmed();
    if (!m_albums.setTargetLength(target, targetLength))
        return false;
    syncAlbums();
    return true;
}

int MemoriesStudioVM::autoPopulateAlbum(const QString &albumId)
{
    ensureStorageSynced();
    const QString target = albumId.trimmed().isEmpty() ? m_activeAlbumId : albumId.trimmed();
    const int placed = m_albums.autoPopulateAlbum(target, m_owner.m_index, m_owner.m_repo, &m_journal);
    m_albumExportStatusLine = QStringLiteral("Curated %1 items").arg(placed);
    syncAlbums();
    syncPurge();
    return placed;
}

bool MemoriesStudioVM::addAlbumItem(const QString &albumId, const QString &captureId)
{
    ensureStorageSynced();
    const QString target = albumId.trimmed().isEmpty() ? m_activeAlbumId : albumId.trimmed();
    if (!m_albums.addAlbumItem(target, captureId, m_owner.m_index))
        return false;
    syncAlbums();
    syncPurge();
    return true;
}

bool MemoriesStudioVM::removeAlbumItem(const QString &albumId, const QString &captureId)
{
    ensureStorageSynced();
    const QString target = albumId.trimmed().isEmpty() ? m_activeAlbumId : albumId.trimmed();
    if (!m_albums.removeAlbumItem(target, captureId))
        return false;
    syncAlbums();
    syncPurge();
    return true;
}

bool MemoriesStudioVM::moveAlbumItem(const QString &albumId, int fromIndex, int toIndex)
{
    ensureStorageSynced();
    const QString target = albumId.trimmed().isEmpty() ? m_activeAlbumId : albumId.trimmed();
    if (!m_albums.moveAlbumItem(target, fromIndex, toIndex))
        return false;
    syncAlbums();
    return true;
}

bool MemoriesStudioVM::setAlbumHero(const QString &albumId, const QString &captureId)
{
    ensureStorageSynced();
    const QString target = albumId.trimmed().isEmpty() ? m_activeAlbumId : albumId.trimmed();
    if (!m_albums.setHeroPhoto(target, captureId, m_owner.m_index))
        return false;
    syncAlbums();
    syncPurge();
    return true;
}

bool MemoriesStudioVM::updateAlbumChapter(const QString &albumId,
                                          const QString &dayDate,
                                          const QString &title,
                                          const QString &narrative)
{
    ensureStorageSynced();
    const QString target = albumId.trimmed().isEmpty() ? m_activeAlbumId : albumId.trimmed();
    if (!m_albums.updateChapter(target, dayDate, title, narrative))
        return false;
    syncAlbums();
    return true;
}

bool MemoriesStudioVM::setClipTrim(const QString &albumId,
                                   const QString &captureId,
                                   int startMs,
                                   int endMs)
{
    ensureStorageSynced();
    const QString target = albumId.trimmed().isEmpty() ? m_activeAlbumId : albumId.trimmed();
    if (!m_albums.setClipTrim(target, captureId, startMs, endMs, m_owner.m_index))
        return false;
    syncAlbums();
    return true;
}

void MemoriesStudioVM::setPrintVendor(const QString &vendorId)
{
    if (!AlbumExportService::printVendorProfile(vendorId).has_value())
        return;
    m_selectedPrintVendor = vendorId.trimmed().toLower();
    syncAlbums();
}

void MemoriesStudioVM::setPackVendor(const QString &vendorId)
{
    if (!AlbumExportService::isEditorPackVendor(vendorId))
        return;
    m_selectedPackVendor = vendorId.trimmed().toLower();
    emit m_owner.albumsChanged();
}

QStringList MemoriesStudioVM::lowDpiWarnings(const QString &albumId, const QString &vendorId) const
{
    const QString target = albumId.trimmed().isEmpty() ? m_activeAlbumId : albumId.trimmed();
    const QString vendor = vendorId.trimmed().isEmpty() ? m_selectedPrintVendor : vendorId.trimmed();
    QStringList out;
    for (const LowDpiWarning &w : m_albums.lowDpiWarnings(target, vendor, m_owner.m_index))
        out.append(w.message);
    return out;
}

bool MemoriesStudioVM::exportPrintPdf(const QString &albumId,
                                      const QString &vendorId,
                                      const QString &outputPdfPath)
{
    ensureStorageSynced();
    const bool ok = m_albums.exportPrintPdf(albumId, vendorId, outputPdfPath, m_owner.m_index);
    m_albumExportStatusLine = ok
        ? (QStringLiteral("Exported PDF for ") + vendorId)
        : QStringLiteral("PDF export failed");
    emit m_owner.albumsChanged();
    return ok;
}

bool MemoriesStudioVM::exportEditorPack(const QString &albumId,
                                        const QString &vendorId,
                                        const QString &outputDirPath)
{
    ensureStorageSynced();
    const bool ok = m_albums.exportEditorPack(albumId, vendorId, outputDirPath, m_owner.m_index);
    m_albumExportStatusLine = ok
        ? (QStringLiteral("Exported editor pack for ") + vendorId)
        : QStringLiteral("Editor pack export failed");
    emit m_owner.albumsChanged();
    return ok;
}

bool MemoriesStudioVM::exportWebAlbum(const QString &albumId,
                                      const QString &outputDirPath,
                                      int expiresDays)
{
    ensureStorageSynced();
    const bool ok = m_albums.exportWebAlbum(albumId, outputDirPath, expiresDays, m_owner.m_index);
    m_albumExportStatusLine = ok
        ? QStringLiteral("Exported web album")
        : QStringLiteral("Web album export failed");
    syncAlbums();
    return ok;
}

bool MemoriesStudioVM::revokeWebAlbum(const QString &albumId)
{
    ensureStorageSynced();
    const bool ok = m_albums.revokeWebAlbum(albumId);
    if (ok)
        m_albumExportStatusLine = QStringLiteral("Revoked web album link");
    syncAlbums();
    return ok;
}

bool MemoriesStudioVM::exportActivePrintPdf()
{
    if (m_activeAlbumId.isEmpty())
        return false;
    const QString base = !effectiveStorageDir().isEmpty() ? effectiveStorageDir() : AppPaths::temp();
    const QString out = QDir(base).filePath(QStringLiteral("exports/") + m_activeAlbumId
                                            + QLatin1Char('_') + m_selectedPrintVendor
                                            + QStringLiteral(".pdf"));
    return exportPrintPdf(m_activeAlbumId, m_selectedPrintVendor, out);
}

bool MemoriesStudioVM::exportActiveEditorPack()
{
    if (m_activeAlbumId.isEmpty())
        return false;
    const QString base = !effectiveStorageDir().isEmpty() ? effectiveStorageDir() : AppPaths::temp();
    const QString out = QDir(base).filePath(QStringLiteral("exports/") + m_activeAlbumId
                                            + QStringLiteral("_pack_") + m_selectedPackVendor);
    return exportEditorPack(m_activeAlbumId, m_selectedPackVendor, out);
}

bool MemoriesStudioVM::exportActiveWebAlbum()
{
    if (m_activeAlbumId.isEmpty())
        return false;
    const QString base = !effectiveStorageDir().isEmpty() ? effectiveStorageDir() : AppPaths::temp();
    const QString out = QDir(base).filePath(QStringLiteral("exports/") + m_activeAlbumId
                                            + QStringLiteral("_web"));
    return exportWebAlbum(m_activeAlbumId, out, 30);
}

bool MemoriesStudioVM::revokeActiveWebAlbum()
{
    if (m_activeAlbumId.isEmpty())
        return false;
    return revokeWebAlbum(m_activeAlbumId);
}

void MemoriesStudioVM::syncRetro()
{
    ensureStorageSynced();
    m_resurfaced = m_retro.resurface(m_owner.m_today,
                                     m_owner.m_index,
                                     m_owner.m_repo,
                                     &m_journal,
                                     m_anniversaryPreview);
    m_resurfacedHeroUrl.clear();
    if (m_resurfaced.available && m_owner.m_index && !m_owner.m_index->mediaRoot().isEmpty()
        && !m_resurfaced.heroRelativePath.isEmpty()) {
        m_resurfacedHeroUrl = m_owner.m_copy.safeFileUrl(
            QUrl::fromLocalFile(QDir(m_owner.m_index->mediaRoot())
                                    .filePath(m_resurfaced.heroRelativePath))
                .toString());
    }
    m_retroState = m_retro.retrospectiveForTrip(QStringLiteral("active"));
    emit m_owner.retroChanged();
}

void MemoriesStudioVM::setAnniversaryPreview(bool enabled)
{
    if (m_anniversaryPreview == enabled)
        return;
    m_anniversaryPreview = enabled;
    syncRetro();
}

bool MemoriesStudioVM::saveRetrospective(const QString &spendReflection,
                                         const QString &unwornItemsNote,
                                         const QString &topExcursions,
                                         const QString &cabinVerdict,
                                         const QString &cashNote,
                                         const QString &lessonsLearned)
{
    ensureStorageSynced();
    TripRetrospective r;
    r.tripKey = QStringLiteral("active");
    r.spendReflection = spendReflection.trimmed();
    r.unwornItemsNote = unwornItemsNote.trimmed();
    r.topExcursions = topExcursions.trimmed();
    r.cabinVerdict = cabinVerdict.trimmed();
    r.cashNote = cashNote.trimmed();
    r.lessonsLearned = lessonsLearned.trimmed();
    const bool ok = m_retro.saveRetrospective(r);
    if (ok) {
        m_retroStatusLine = QStringLiteral("Saved retrospective notes");
        syncRetro();
    }
    return ok;
}

bool MemoriesStudioVM::useRetrospectiveNextTime(const QString &spendReflection,
                                                const QString &unwornItemsNote,
                                                const QString &topExcursions,
                                                const QString &cabinVerdict,
                                                const QString &cashNote,
                                                const QString &lessonsLearned)
{
    ensureStorageSynced();
    TripRetrospective r;
    r.tripKey = QStringLiteral("active");
    r.spendReflection = spendReflection.trimmed();
    r.unwornItemsNote = unwornItemsNote.trimmed();
    r.topExcursions = topExcursions.trimmed();
    r.cabinVerdict = cabinVerdict.trimmed();
    r.cashNote = cashNote.trimmed();
    r.lessonsLearned = lessonsLearned.trimmed();
    const bool ok = m_retro.saveNextTripDefaults(r);
    if (ok) {
        m_retroStatusLine = QStringLiteral("Saved defaults for next trip");
        syncRetro();
    }
    return ok;
}
