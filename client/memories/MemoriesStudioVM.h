#pragma once

#include "memories/AlbumExportService.h"
#include "memories/JournalService.h"
#include "memories/MediaPurgeService.h"
#include "memories/RetrospectiveService.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

class QAbstractItemModel;
class MemoriesViewModel;

class MemoriesStudioVM : public QObject
{
    Q_OBJECT
public:
    explicit MemoriesStudioVM(MemoriesViewModel &owner);

    void setStorageDir(const QString &dir);
    QString effectiveStorageDir() const;
    void syncAll();
    void syncJournal();
    void syncPurge();
    void syncAlbums();
    void syncRetro();

    JournalService &journalService() { return m_journal; }
    const JournalService &journalService() const { return m_journal; }
    MediaPurgeService &purgeService() { return m_purge; }
    const MediaPurgeService &purgeService() const { return m_purge; }
    AlbumExportService &albumService() { return m_albums; }
    const AlbumExportService &albumService() const { return m_albums; }
    RetrospectiveService &retroService() { return m_retro; }
    const RetrospectiveService &retroService() const { return m_retro; }

    // Journal
    QStringList journalDays() const { return m_journalDays; }
    QString journalDay() const { return m_journalDay; }
    QString journalDayHeading() const;
    QString journalText() const { return m_journalText; }
    QString journalClockLine() const { return m_journalClockLine; }
    QString journalStatusLine() const { return m_journalStatusLine; }
    QVariantList journalOccasions() const { return m_journalOccasions; }
    QAbstractItemModel *journalCaptures() const;
    void selectJournalDay(const QString &dayDate);
    QString draftJournalForDay(const QString &dayDate);
    bool saveJournalForDay(const QString &dayDate, const QString &text);
    bool attachMemoryToOccasion(const QString &captureId, const QString &occasionId);
    QString occasionForMemory(const QString &captureId) const;
    QString adjustDayClockOffset(const QString &dayDate, int deltaMinutes);

    // Purge
    QString unbackedScopeWarningLine() const;
    QString purgeSummaryLine() const { return m_purgeSummaryLine; }
    bool purgeWithheld() const { return m_purgeWithheld; }
    QString purgeDayFilter() const { return m_purgeDayFilter; }
    QAbstractItemModel *purgeCandidates() const;
    void runPurgePass(const QString &dayDate, bool overrideUnbacked);
    void togglePurgeCandidate(const QString &captureId);
    QString executePurge(bool overrideUnbacked);

    // Albums & Exports
    QVariantList albumsList() const { return m_albumsList; }
    QString activeAlbumId() const { return m_activeAlbumId; }
    QString activeAlbumTitleLine() const { return m_activeAlbumTitleLine; }
    QString albumTargetLine() const { return m_albumTargetLine; }
    int activeAlbumTargetLength() const { return m_activeAlbumTargetLength; }
    QString albumDpiWarningLine() const { return m_albumDpiWarningLine; }
    QString albumExportStatusLine() const { return m_albumExportStatusLine; }
    QVariantList activeAlbumChapters() const { return m_activeAlbumChapters; }
    QAbstractItemModel *activeAlbumItems() const;
    QString selectedPrintVendor() const { return m_selectedPrintVendor; }
    QString selectedPackVendor() const { return m_selectedPackVendor; }

    QString createAlbum(const QString &title, const QString &audience, const QString &subtitle);
    bool selectAlbum(const QString &albumId);
    bool deleteAlbum(const QString &albumId);
    bool setAlbumTargetLength(const QString &albumId, int targetLength);
    int autoPopulateAlbum(const QString &albumId);
    bool addAlbumItem(const QString &albumId, const QString &captureId);
    bool removeAlbumItem(const QString &albumId, const QString &captureId);
    bool moveAlbumItem(const QString &albumId, int fromIndex, int toIndex);
    bool setAlbumHero(const QString &albumId, const QString &captureId);
    bool updateAlbumChapter(const QString &albumId,
                            const QString &dayDate,
                            const QString &title,
                            const QString &narrative);
    bool setClipTrim(const QString &albumId, const QString &captureId, int startMs, int endMs);
    void setPrintVendor(const QString &vendorId);
    void setPackVendor(const QString &vendorId);
    QStringList lowDpiWarnings(const QString &albumId, const QString &vendorId) const;
    bool exportPrintPdf(const QString &albumId,
                        const QString &vendorId,
                        const QString &outputPdfPath);
    bool exportEditorPack(const QString &albumId,
                          const QString &vendorId,
                          const QString &outputDirPath);
    bool exportWebAlbum(const QString &albumId,
                        const QString &outputDirPath,
                        int expiresDays);
    bool revokeWebAlbum(const QString &albumId);
    bool exportActivePrintPdf();
    bool exportActiveEditorPack();
    bool exportActiveWebAlbum();
    bool revokeActiveWebAlbum();

    // Resurfacing & Retrospective
    bool resurfacedAvailable() const { return m_resurfaced.available; }
    bool resurfacedPreview() const { return m_anniversaryPreview; }
    QString resurfacedHeadline() const { return m_resurfaced.headline; }
    QString resurfacedSnippet() const { return m_resurfaced.journalSnippet; }
    QString resurfacedHeroUrl() const { return m_resurfacedHeroUrl; }
    QString retroSpendText() const { return m_retroState.spendReflection; }
    QString retroUnwornText() const { return m_retroState.unwornItemsNote; }
    QString retroExcursionsText() const { return m_retroState.topExcursions; }
    QString retroCabinText() const { return m_retroState.cabinVerdict; }
    QString retroCashText() const { return m_retroState.cashNote; }
    QString retroLessonsText() const { return m_retroState.lessonsLearned; }
    QString retroStatusLine() const { return m_retroStatusLine; }

    void setAnniversaryPreview(bool enabled);
    bool saveRetrospective(const QString &spendReflection,
                           const QString &unwornItemsNote,
                           const QString &topExcursions,
                           const QString &cabinVerdict,
                           const QString &cashNote,
                           const QString &lessonsLearned);
    bool useRetrospectiveNextTime(const QString &spendReflection,
                                  const QString &unwornItemsNote,
                                  const QString &topExcursions,
                                  const QString &cabinVerdict,
                                  const QString &cashNote,
                                  const QString &lessonsLearned);

private:
    void ensureStorageSynced();

    MemoriesViewModel &m_owner;
    QString m_storageDir;
    JournalService m_journal;
    MediaPurgeService m_purge;
    AlbumExportService m_albums;
    RetrospectiveService m_retro;

    QStringList m_journalDays;
    QString m_journalDay;
    QString m_journalText;
    QString m_journalClockLine;
    QString m_journalStatusLine;
    QVariantList m_journalOccasions;

    QString m_purgeDayFilter;
    bool m_purgeOverrideUnbacked{false};
    bool m_purgeWithheld{false};
    QString m_purgeSummaryLine;
    QStringList m_purgeApprovedIds;
    bool m_purgeSelectionTouched{false};

    QVariantList m_albumsList;
    QString m_activeAlbumId;
    QString m_activeAlbumTitleLine;
    QString m_albumTargetLine;
    int m_activeAlbumTargetLength{30};
    QString m_albumDpiWarningLine;
    QString m_albumExportStatusLine;
    QVariantList m_activeAlbumChapters;
    QString m_selectedPrintVendor{QStringLiteral("blurb_10x8")};
    QString m_selectedPackVendor{QStringLiteral("shutterfly")};

    bool m_anniversaryPreview{false};
    ResurfacedMemory m_resurfaced;
    QString m_resurfacedHeroUrl;
    TripRetrospective m_retroState;
    QString m_retroStatusLine;
};
