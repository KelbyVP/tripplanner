#pragma once

#include "capture/CaptureIndex.h"
#include "backup/DriveBackupController.h"
#include "capture/DriveSignIn.h"
#include "capture/LibraryScanner.h"
#include "faces/EnrollmentPhoto.h"
#include "faces/FaceIndex.h"
#include "memories/BannerPolicy.h"
#include "memories/VoyageStatsService.h"
#include "memories/MemoriesListVM.h"
#include "memories/MemoryDetailVM.h"
#include "memories/MemoryOverlayState.h"
#include "memories/PeopleVM.h"
#include "memories/ReviewTrayVM.h"
#include "memories/VoyageStatsVM.h"
#include "memories/MemoriesBackupVM.h"
#include "memories/ShareGate.h"
#include "memories/MemoriesCopy.h"
#include "memories/MemoriesStudioVM.h"

#include <QAbstractListModel>
#include <QDate>
#include <QObject>
#include <QQmlEngine>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVector>

class CaptureController;
class LocationSource;
class ScreeningService;

struct MemoryRowView {
    QString id;
    QString kind;
    QString source;
    QString poster;
    QString fileUrl;
    QString transcript;
    QString caption;
    QString dayDate;
    QString shipTime;
    QString kindLabel;
    QString durationLine;
    bool isHeader{false};
    bool isTrash{false};
    QString trashLeaveLine;
    bool preselected{false};
    QString groupId;
    int groupExtraCount{0};
    QString groupExtraLine;
    bool needsDay{false};
    QString confidenceWord;
    QString reasonLine;
    QStringList dayChips;
    QStringList plainDays;
    QString whenLine;
    QString placeLine;
};

class MemoryListModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        KindRole,
        SourceRole,
        PosterRole,
        FileUrlRole,
        TranscriptRole,
        CaptionRole,
        DayDateRole,
        ShipTimeRole,
        KindLabelRole,
        DurationLineRole,
        IsHeaderRole,
        IsTrashRole,
        TrashLeaveLineRole,
        PreselectedRole,
        GroupIdRole,
        GroupExtraCountRole,
        GroupExtraLineRole,
        NeedsDayRole,
        ConfidenceWordRole,
        ReasonLineRole,
        DayChipsRole,
        PlainDaysRole,
        WhenLineRole,
        PlaceLineRole
    };
    explicit MemoryListModel(QObject *parent = nullptr);
    void setRows(const QVector<MemoryRowView> &rows);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    const QVector<MemoryRowView> &rows() const { return m_rows; }

private:
    QVector<MemoryRowView> m_rows;
};

/// Brief 18. Memories tab. Painter over CaptureIndex. Null index is empty.
/// No network, no channel type, no fixture memories.
class MemoriesViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Memories)
    QML_SINGLETON

    Q_PROPERTY(QAbstractItemModel *items READ items NOTIFY itemsChanged)
    Q_PROPERTY(QAbstractItemModel *trashItems READ trashItems NOTIFY trashChanged)
    Q_PROPERTY(QAbstractItemModel *matches READ matches NOTIFY matchesChanged)
    Q_PROPERTY(QAbstractItemModel *enrollCandidates READ enrollCandidates NOTIFY enrollCandidatesChanged)
    Q_PROPERTY(QAbstractItemModel *tray READ tray NOTIFY trayChanged)
    Q_PROPERTY(bool hasItems READ hasItems NOTIFY itemsChanged)
    Q_PROPERTY(int count READ count NOTIFY itemsChanged)
    Q_PROPERTY(int capturedCount READ capturedCount NOTIFY itemsChanged)
    Q_PROPERTY(QString filterEmptyLine READ filterEmptyLine NOTIFY itemsChanged)
    Q_PROPERTY(int trashCount READ trashCount NOTIFY trashChanged)
    Q_PROPERTY(QString emptyLine READ emptyLine NOTIFY itemsChanged)
    Q_PROPERTY(QString trashLabel READ trashLabel NOTIFY trashChanged)
    Q_PROPERTY(QString keepLabel READ keepLabel CONSTANT)
    Q_PROPERTY(QString trashAction READ trashAction CONSTANT)
    Q_PROPERTY(QString confirmLabel READ confirmLabel CONSTANT)
    Q_PROPERTY(QString restoreLabel READ restoreLabel CONSTANT)
    Q_PROPERTY(QString captionLabel READ captionLabel CONSTANT)
    Q_PROPERTY(QString photoLabel READ photoLabel CONSTANT)
    Q_PROPERTY(QString addPhotosLabel READ addPhotosLabel CONSTANT)
    Q_PROPERTY(QString videoLabel READ videoLabel CONSTANT)
    Q_PROPERTY(QString voiceLabel READ voiceLabel CONSTANT)
    Q_PROPERTY(QString takePhotoLabel READ takePhotoLabel CONSTANT)
    Q_PROPERTY(QString takeVideoLabel READ takeVideoLabel CONSTANT)
    Q_PROPERTY(QString takeVoiceLabel READ takeVoiceLabel CONSTANT)
    Q_PROPERTY(QString stopLabel READ stopLabel CONSTANT)
    Q_PROPERTY(QString localOnlyLine READ localOnlyLine CONSTANT)
    Q_PROPERTY(QString libraryLabel READ libraryLabel CONSTANT)
    Q_PROPERTY(QString backLabel READ backLabel CONSTANT)
    Q_PROPERTY(QString resetLabel READ resetLabel CONSTANT)
    Q_PROPERTY(QString noteLabel READ noteLabel CONSTANT)
    Q_PROPERTY(QString nextLabel READ nextLabel CONSTANT)
    Q_PROPERTY(QString previousLabel READ previousLabel CONSTANT)
    Q_PROPERTY(QString placeUnknownLine READ placeUnknownLine CONSTANT)
    Q_PROPERTY(QString doneLabel READ doneLabel CONSTANT)
    Q_PROPERTY(QString kindFilter READ kindFilter NOTIFY kindFilterChanged)
    Q_PROPERTY(QString allLabel READ allLabel CONSTANT)
    Q_PROPERTY(QString selectedCaption READ selectedCaption NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedKind READ selectedKind NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedSource READ selectedSource NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedPoster READ selectedPoster NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedTranscript READ selectedTranscript NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedDay READ selectedDay NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedWhen READ selectedWhen NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedWhere READ selectedWhere NOTIFY selectionChanged)
    Q_PROPERTY(QString durationLine READ durationLine NOTIFY selectionChanged)
    Q_PROPERTY(QString trashLeaveLine READ trashLeaveLine NOTIFY selectionChanged)
    Q_PROPERTY(bool trashOpen READ trashOpen NOTIFY trashOpenChanged)
    Q_PROPERTY(bool confirmOpen READ confirmOpen NOTIFY confirmOpenChanged)
    Q_PROPERTY(QString scopeLabel READ scopeLabel CONSTANT)
    Q_PROPERTY(QString enrollLabel READ enrollLabel CONSTANT)
    Q_PROPERTY(QString enrollPromptLine READ enrollPromptLine CONSTANT)
    Q_PROPERTY(QString confirmMatchLabel READ confirmMatchLabel CONSTANT)
    Q_PROPERTY(QString noMatchLine READ noMatchLine NOTIFY matchesChanged)
    Q_PROPERTY(QString enrollStatusLine READ enrollStatusLine NOTIFY enrollCandidatesChanged)
    Q_PROPERTY(int selectedEnrollCount READ selectedEnrollCount NOTIFY enrollCandidatesChanged)
    Q_PROPERTY(QStringList selectedEnrollIds READ selectedEnrollIds NOTIFY enrollCandidatesChanged)
    Q_PROPERTY(QString scopeName READ scopeName NOTIFY scopeChanged)
    Q_PROPERTY(int pendingCount READ pendingCount NOTIFY trayChanged)
    Q_PROPERTY(QString pendingBadge READ pendingBadge NOTIFY trayChanged)
    Q_PROPERTY(bool bannerVisible READ bannerVisible NOTIFY bannerChanged)
    Q_PROPERTY(QString bannerLine READ bannerLine CONSTANT)
    Q_PROPERTY(QString approveDayLabel READ approveDayLabel CONSTANT)
    Q_PROPERTY(QString chooseDayLabel READ chooseDayLabel CONSTANT)
    Q_PROPERTY(QString shareDayLabel READ shareDayLabel CONSTANT)
    Q_PROPERTY(bool shareDayEnabled READ shareDayEnabled NOTIFY screeningChanged)
    Q_PROPERTY(QString shareDayBlockedLine READ shareDayBlockedLine NOTIFY screeningChanged)
    Q_PROPERTY(QString needsDayLabel READ needsDayLabel CONSTANT)
    Q_PROPERTY(QString pickerFallbackLine READ pickerFallbackLine NOTIFY trayChanged)
    Q_PROPERTY(QString confidenceWord READ confidenceWord NOTIFY selectionChanged)
    Q_PROPERTY(QString reasonLine READ selectedReasonLine NOTIFY selectionChanged)
    Q_PROPERTY(QString useForNextLabel READ useForNextLabel CONSTANT)
    Q_PROPERTY(QStringList dayChips READ dayChips NOTIFY selectionChanged)
    Q_PROPERTY(int groupExtraCount READ groupExtraCount NOTIFY selectionChanged)
    Q_PROPERTY(bool trayOpen READ trayOpen NOTIFY trayOpenChanged)
    Q_PROPERTY(bool searchOpen READ searchOpen NOTIFY searchOpenChanged)
    Q_PROPERTY(bool voyageStatsAvailable READ voyageStatsAvailable NOTIFY voyageStatsChanged)
    Q_PROPERTY(QString voyageDistanceLine READ voyageDistanceLine NOTIFY voyageStatsChanged)
    Q_PROPERTY(QString voyageCountriesLine READ voyageCountriesLine NOTIFY voyageStatsChanged)
    Q_PROPERTY(QString voyageDurationLine READ voyageDurationLine NOTIFY voyageStatsChanged)
    Q_PROPERTY(QString voyagePortSeaLine READ voyagePortSeaLine NOTIFY voyageStatsChanged)
    Q_PROPERTY(QString voyageSpanLine READ voyageSpanLine NOTIFY voyageStatsChanged)
    Q_PROPERTY(QString voyageHeaderTitle READ voyageHeaderTitle CONSTANT)
    Q_PROPERTY(QString metricSailedLabel READ metricSailedLabel CONSTANT)
    Q_PROPERTY(QString metricCountriesLabel READ metricCountriesLabel CONSTANT)
    Q_PROPERTY(QString metricDaysLabel READ metricDaysLabel CONSTANT)
    Q_PROPERTY(QString metricPortsLabel READ metricPortsLabel CONSTANT)
    Q_PROPERTY(QString connectDriveLabel READ connectDriveLabel CONSTANT)
    Q_PROPERTY(QString notNowLabel READ notNowLabel CONSTANT)
    Q_PROPERTY(QString noOffPhoneCopyLine READ noOffPhoneCopyLine CONSTANT)
    Q_PROPERTY(QString driveSpaceLine READ driveSpaceLine NOTIFY driveChanged)
    Q_PROPERTY(bool driveConnected READ driveConnected NOTIFY driveChanged)

    // Sub-tab & People Search chrome labels
    Q_PROPERTY(QString journalTabLabel READ journalTabLabel CONSTANT)
    Q_PROPERTY(QString albumsTabLabel READ albumsTabLabel CONSTANT)
    Q_PROPERTY(QString purgeTabLabel READ purgeTabLabel CONSTANT)
    Q_PROPERTY(QString retroTabLabel READ retroTabLabel CONSTANT)
    Q_PROPERTY(QString peopleTabLabel READ peopleTabLabel CONSTANT)
    Q_PROPERTY(QString personalScopeLabel READ personalScopeLabel CONSTANT)
    Q_PROPERTY(QString coupleScopeLabel READ coupleScopeLabel CONSTANT)
    Q_PROPERTY(QString tripScopeLabel READ tripScopeLabel CONSTANT)
    Q_PROPERTY(QString personNamePlaceholder READ personNamePlaceholder CONSTANT)
    Q_PROPERTY(QString findPersonLabel READ findPersonLabel CONSTANT)

    // Journal binds
    Q_PROPERTY(QString draftJournalLabel READ draftJournalLabel CONSTANT)
    Q_PROPERTY(QString saveJournalLabel READ saveJournalLabel CONSTANT)
    Q_PROPERTY(QString journalEmptyLine READ journalEmptyLine CONSTANT)
    Q_PROPERTY(QString clockMinusHourLabel READ clockMinusHourLabel CONSTANT)
    Q_PROPERTY(QString clockMinusQuarterLabel READ clockMinusQuarterLabel CONSTANT)
    Q_PROPERTY(QString clockPlusQuarterLabel READ clockPlusQuarterLabel CONSTANT)
    Q_PROPERTY(QString clockPlusHourLabel READ clockPlusHourLabel CONSTANT)
    Q_PROPERTY(QString occasionTagHeading READ occasionTagHeading CONSTANT)
    Q_PROPERTY(QStringList journalDays READ journalDays NOTIFY journalChanged)
    Q_PROPERTY(QString journalDay READ journalDay NOTIFY journalChanged)
    Q_PROPERTY(QString journalDayHeading READ journalDayHeading NOTIFY journalChanged)
    Q_PROPERTY(QString journalText READ journalText NOTIFY journalChanged)
    Q_PROPERTY(QString journalClockLine READ journalClockLine NOTIFY journalChanged)
    Q_PROPERTY(QString journalStatusLine READ journalStatusLine NOTIFY journalChanged)
    Q_PROPERTY(QVariantList journalOccasions READ journalOccasions NOTIFY journalChanged)
    Q_PROPERTY(QAbstractItemModel *journalCaptures READ journalCaptures NOTIFY journalChanged)

    // Purge & rule 7 backup guard binds
    Q_PROPERTY(QString purgeDayPassLabel READ purgeDayPassLabel CONSTANT)
    Q_PROPERTY(QString purgeTripPassLabel READ purgeTripPassLabel CONSTANT)
    Q_PROPERTY(QString purgeExecuteLabel READ purgeExecuteLabel CONSTANT)
    Q_PROPERTY(QString purgeOverrideLabel READ purgeOverrideLabel CONSTANT)
    Q_PROPERTY(QString purgeEmptyLine READ purgeEmptyLine CONSTANT)
    Q_PROPERTY(QString unbackedScopeWarningLine READ unbackedScopeWarningLine NOTIFY purgeChanged)
    Q_PROPERTY(QString trashWarningLine READ trashWarningLine NOTIFY purgeChanged)
    Q_PROPERTY(QString purgeSummaryLine READ purgeSummaryLine NOTIFY purgeChanged)
    Q_PROPERTY(bool purgeWithheld READ purgeWithheld NOTIFY purgeChanged)
    Q_PROPERTY(QString purgeDayFilter READ purgeDayFilter NOTIFY purgeChanged)
    Q_PROPERTY(QAbstractItemModel *purgeCandidates READ purgeCandidates NOTIFY purgeChanged)

    // Albums & export binds
    Q_PROPERTY(QString newAlbumLabel READ newAlbumLabel CONSTANT)
    Q_PROPERTY(QString groupAudienceLabel READ groupAudienceLabel CONSTANT)
    Q_PROPERTY(QString publicAudienceLabel READ publicAudienceLabel CONSTANT)
    Q_PROPERTY(QString curateAlbumLabel READ curateAlbumLabel CONSTANT)
    Q_PROPERTY(QString targetMinusLabel READ targetMinusLabel CONSTANT)
    Q_PROPERTY(QString targetPlusLabel READ targetPlusLabel CONSTANT)
    Q_PROPERTY(QString moveUpLabel READ moveUpLabel CONSTANT)
    Q_PROPERTY(QString moveDownLabel READ moveDownLabel CONSTANT)
    Q_PROPERTY(QString setHeroLabel READ setHeroLabel CONSTANT)
    Q_PROPERTY(QString exportPdfLabel READ exportPdfLabel CONSTANT)
    Q_PROPERTY(QString exportPackLabel READ exportPackLabel CONSTANT)
    Q_PROPERTY(QString exportWebLabel READ exportWebLabel CONSTANT)
    Q_PROPERTY(QString revokeWebLabel READ revokeWebLabel CONSTANT)
    Q_PROPERTY(QString albumsEmptyLine READ albumsEmptyLine CONSTANT)
    Q_PROPERTY(QString blurbVendorLabel READ blurbVendorLabel CONSTANT)
    Q_PROPERTY(QString luluVendorLabel READ luluVendorLabel CONSTANT)
    Q_PROPERTY(QString printiqueVendorLabel READ printiqueVendorLabel CONSTANT)
    Q_PROPERTY(QString shutterflyVendorLabel READ shutterflyVendorLabel CONSTANT)
    Q_PROPERTY(QString mixbookVendorLabel READ mixbookVendorLabel CONSTANT)
    Q_PROPERTY(QString artifactVendorLabel READ artifactVendorLabel CONSTANT)
    Q_PROPERTY(QVariantList albumsList READ albumsList NOTIFY albumsChanged)
    Q_PROPERTY(QString activeAlbumId READ activeAlbumId NOTIFY albumsChanged)
    Q_PROPERTY(QString activeAlbumTitleLine READ activeAlbumTitleLine NOTIFY albumsChanged)
    Q_PROPERTY(QString albumTargetLine READ albumTargetLine NOTIFY albumsChanged)
    Q_PROPERTY(int activeAlbumTargetLength READ activeAlbumTargetLength NOTIFY albumsChanged)
    Q_PROPERTY(QString albumDpiWarningLine READ albumDpiWarningLine NOTIFY albumsChanged)
    Q_PROPERTY(QString albumExportStatusLine READ albumExportStatusLine NOTIFY albumsChanged)
    Q_PROPERTY(QVariantList activeAlbumChapters READ activeAlbumChapters NOTIFY albumsChanged)
    Q_PROPERTY(QAbstractItemModel *activeAlbumItems READ activeAlbumItems NOTIFY albumsChanged)
    Q_PROPERTY(QString selectedPrintVendor READ selectedPrintVendor NOTIFY albumsChanged)
    Q_PROPERTY(QString selectedPackVendor READ selectedPackVendor NOTIFY albumsChanged)

    // 1-Year Resurfacing & Retrospective binds
    Q_PROPERTY(QString previewAnniversaryLabel READ previewAnniversaryLabel CONSTANT)
    Q_PROPERTY(QString spendReflectionLabel READ spendReflectionLabel CONSTANT)
    Q_PROPERTY(QString unwornItemsLabel READ unwornItemsLabel CONSTANT)
    Q_PROPERTY(QString topExcursionsLabel READ topExcursionsLabel CONSTANT)
    Q_PROPERTY(QString cabinVerdictLabel READ cabinVerdictLabel CONSTANT)
    Q_PROPERTY(QString cashNoteLabel READ cashNoteLabel CONSTANT)
    Q_PROPERTY(QString lessonsLearnedLabel READ lessonsLearnedLabel CONSTANT)
    Q_PROPERTY(QString saveRetroLabel READ saveRetroLabel CONSTANT)
    Q_PROPERTY(QString useNextTimeLabel READ useNextTimeLabel CONSTANT)
    Q_PROPERTY(bool resurfacedAvailable READ resurfacedAvailable NOTIFY retroChanged)
    Q_PROPERTY(bool resurfacedPreview READ resurfacedPreview NOTIFY retroChanged)
    Q_PROPERTY(QString resurfacedHeadline READ resurfacedHeadline NOTIFY retroChanged)
    Q_PROPERTY(QString resurfacedSnippet READ resurfacedSnippet NOTIFY retroChanged)
    Q_PROPERTY(QString resurfacedHeroUrl READ resurfacedHeroUrl NOTIFY retroChanged)
    Q_PROPERTY(QString retroSpendText READ retroSpendText NOTIFY retroChanged)
    Q_PROPERTY(QString retroUnwornText READ retroUnwornText NOTIFY retroChanged)
    Q_PROPERTY(QString retroExcursionsText READ retroExcursionsText NOTIFY retroChanged)
    Q_PROPERTY(QString retroCabinText READ retroCabinText NOTIFY retroChanged)
    Q_PROPERTY(QString retroCashText READ retroCashText NOTIFY retroChanged)
    Q_PROPERTY(QString retroLessonsText READ retroLessonsText NOTIFY retroChanged)
    Q_PROPERTY(QString retroStatusLine READ retroStatusLine NOTIFY retroChanged)

public:
    explicit MemoriesViewModel(QObject *parent,
                               const IClock &clock = systemClock());

    static MemoriesViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    void setIndex(CaptureIndex *index);
    CaptureIndex *index() const { return m_index; }
    void setFaceIndex(FaceIndex *faces);
    FaceIndex *faceIndex() const { return m_faces; }
    void setCapture(CaptureController *capture);
    void setOffers(const QVector<ScanOffer> &offers);
    void setLibraryAccess(LibraryAccess access);
    void setToday(const QDate &today);
    void setStorageDir(const QString &dir);
    void setTripRepository(ITripRepository *repo);

    QAbstractItemModel *items() const;
    QAbstractItemModel *trashItems() const;
    QAbstractItemModel *matches() const;
    QAbstractItemModel *enrollCandidates() const;
    QAbstractItemModel *tray() const;
    bool hasItems() const;
    int count() const;
    int capturedCount() const { return m_capturedCount; }
    QString filterEmptyLine() const;
    int trashCount() const;
    QString emptyLine() const;
    QString trashLabel() const;
    QString keepLabel() const;
    QString trashAction() const;
    QString confirmLabel() const;
    QString restoreLabel() const;
    QString captionLabel() const;
    QString photoLabel() const;
    QString addPhotosLabel() const;
    QString videoLabel() const;
    QString voiceLabel() const;
    QString takePhotoLabel() const;
    QString takeVideoLabel() const;
    QString takeVoiceLabel() const;
    QString stopLabel() const;
    QString localOnlyLine() const;
    QString libraryLabel() const;
    QString backLabel() const;
    QString resetLabel() const;
    QString noteLabel() const;
    QString nextLabel() const;
    QString previousLabel() const;
    QString placeUnknownLine() const;
    QString doneLabel() const;
    QString kindFilter() const { return m_kindFilter; }
    QString allLabel() const;
    QString selectedCaption() const { return m_selectedCaption; }
    QString selectedKind() const { return m_selectedKind; }
    QString selectedSource() const { return m_selectedSource; }
    QString selectedPoster() const { return m_selectedPoster; }
    QString selectedTranscript() const { return m_selectedTranscript; }
    QString selectedDay() const { return m_selectedDay; }
    QString selectedWhen() const { return m_selectedWhen; }
    QString selectedWhere() const { return m_selectedWhere; }
    QString durationLine() const { return m_durationLine; }
    QString trashLeaveLine() const { return m_trashLeaveLine; }
    bool trashOpen() const { return m_trashOpen; }
    bool confirmOpen() const { return m_confirmOpen; }
    QString scopeLabel() const;
    QString enrollLabel() const;
    QString enrollPromptLine() const;
    QString confirmMatchLabel() const;
    QString noMatchLine() const;
    QString enrollStatusLine() const;
    int selectedEnrollCount() const;
    QStringList selectedEnrollIds() const;
    QString scopeName() const { return m_scopeName; }
    int pendingCount() const;
    QString pendingBadge() const;
    bool bannerVisible() const { return m_bannerVisible; }
    QString bannerLine() const;
    QString approveDayLabel() const;
    QString chooseDayLabel() const;
    QString shareDayLabel() const;
    bool shareDayEnabled() const;
    QString shareDayBlockedLine() const;
    QString needsDayLabel() const;
    QString pickerFallbackLine() const;
    QString confidenceWord() const { return m_confidenceWord; }
    QString selectedReasonLine() const { return m_reasonLine; }
    QString useForNextLabel() const;
    QStringList dayChips() const { return m_dayChips; }
    int groupExtraCount() const { return m_groupExtraCount; }
    bool trayOpen() const { return m_trayOpen; }
    bool searchOpen() const { return m_searchOpen; }
    bool voyageStatsAvailable() const { return m_voyageStatsAvailable; }
    QString voyageDistanceLine() const { return m_voyageDistanceLine; }
    QString voyageCountriesLine() const { return m_voyageCountriesLine; }
    QString voyageDurationLine() const { return m_voyageDurationLine; }
    QString voyagePortSeaLine() const { return m_voyagePortSeaLine; }
    QString voyageSpanLine() const { return m_voyageSpanLine; }
    QString voyageHeaderTitle() const;
    QString metricSailedLabel() const;
    QString metricCountriesLabel() const;
    QString metricDaysLabel() const;
    QString metricPortsLabel() const;

    QString connectDriveLabel() const;
    QString notNowLabel() const;
    QString noOffPhoneCopyLine() const;
    QString driveSpaceLine() const;
    bool driveConnected() const;

    // Chrome label getters for new views
    QString journalTabLabel() const { return m_copy.journalTabLabel(); }
    QString albumsTabLabel() const { return m_copy.albumsTabLabel(); }
    QString purgeTabLabel() const { return m_copy.purgeTabLabel(); }
    QString retroTabLabel() const { return m_copy.retroTabLabel(); }
    QString peopleTabLabel() const { return m_copy.peopleTabLabel(); }
    QString personalScopeLabel() const { return m_copy.personalScopeLabel(); }
    QString coupleScopeLabel() const { return m_copy.coupleScopeLabel(); }
    QString tripScopeLabel() const { return m_copy.tripScopeLabel(); }
    QString personNamePlaceholder() const { return m_copy.personNamePlaceholder(); }
    QString findPersonLabel() const { return m_copy.findPersonLabel(); }

    QString draftJournalLabel() const { return m_copy.draftJournalLabel(); }
    QString saveJournalLabel() const { return m_copy.saveJournalLabel(); }
    QString journalEmptyLine() const { return m_copy.journalEmptyLine(); }
    QString clockMinusHourLabel() const { return m_copy.clockMinusHourLabel(); }
    QString clockMinusQuarterLabel() const { return m_copy.clockMinusQuarterLabel(); }
    QString clockPlusQuarterLabel() const { return m_copy.clockPlusQuarterLabel(); }
    QString clockPlusHourLabel() const { return m_copy.clockPlusHourLabel(); }
    QString occasionTagHeading() const { return m_copy.occasionTagHeading(); }

    QString purgeDayPassLabel() const { return m_copy.purgeDayPassLabel(); }
    QString purgeTripPassLabel() const { return m_copy.purgeTripPassLabel(); }
    QString purgeExecuteLabel() const { return m_copy.purgeExecuteLabel(); }
    QString purgeOverrideLabel() const { return m_copy.purgeOverrideLabel(); }
    QString purgeEmptyLine() const { return m_copy.purgeEmptyLine(); }

    QString newAlbumLabel() const { return m_copy.newAlbumLabel(); }
    QString groupAudienceLabel() const { return m_copy.groupAudienceLabel(); }
    QString publicAudienceLabel() const { return m_copy.publicAudienceLabel(); }
    QString curateAlbumLabel() const { return m_copy.curateAlbumLabel(); }
    QString targetMinusLabel() const { return m_copy.targetMinusLabel(); }
    QString targetPlusLabel() const { return m_copy.targetPlusLabel(); }
    QString moveUpLabel() const { return m_copy.moveUpLabel(); }
    QString moveDownLabel() const { return m_copy.moveDownLabel(); }
    QString setHeroLabel() const { return m_copy.setHeroLabel(); }
    QString exportPdfLabel() const { return m_copy.exportPdfLabel(); }
    QString exportPackLabel() const { return m_copy.exportPackLabel(); }
    QString exportWebLabel() const { return m_copy.exportWebLabel(); }
    QString revokeWebLabel() const { return m_copy.revokeWebLabel(); }
    QString albumsEmptyLine() const { return m_copy.albumsEmptyLine(); }
    QString blurbVendorLabel() const { return m_copy.blurbVendorLabel(); }
    QString luluVendorLabel() const { return m_copy.luluVendorLabel(); }
    QString printiqueVendorLabel() const { return m_copy.printiqueVendorLabel(); }
    QString shutterflyVendorLabel() const { return m_copy.shutterflyVendorLabel(); }
    QString mixbookVendorLabel() const { return m_copy.mixbookVendorLabel(); }
    QString artifactVendorLabel() const { return m_copy.artifactVendorLabel(); }

    QString previewAnniversaryLabel() const { return m_copy.previewAnniversaryLabel(); }
    QString spendReflectionLabel() const { return m_copy.spendReflectionLabel(); }
    QString unwornItemsLabel() const { return m_copy.unwornItemsLabel(); }
    QString topExcursionsLabel() const { return m_copy.topExcursionsLabel(); }
    QString cabinVerdictLabel() const { return m_copy.cabinVerdictLabel(); }
    QString cashNoteLabel() const { return m_copy.cashNoteLabel(); }
    QString lessonsLearnedLabel() const { return m_copy.lessonsLearnedLabel(); }
    QString saveRetroLabel() const { return m_copy.saveRetroLabel(); }
    QString useNextTimeLabel() const { return m_copy.useNextTimeLabel(); }

    // Studio state getters
    QStringList journalDays() const { return m_studio.journalDays(); }
    QString journalDay() const { return m_studio.journalDay(); }
    QString journalDayHeading() const { return m_studio.journalDayHeading(); }
    QString journalText() const { return m_studio.journalText(); }
    QString journalClockLine() const { return m_studio.journalClockLine(); }
    QString journalStatusLine() const { return m_studio.journalStatusLine(); }
    QVariantList journalOccasions() const { return m_studio.journalOccasions(); }
    QAbstractItemModel *journalCaptures() const { return m_studio.journalCaptures(); }

    QString unbackedScopeWarningLine() const { return m_studio.unbackedScopeWarningLine(); }
    QString trashWarningLine() const;
    QString purgeSummaryLine() const { return m_studio.purgeSummaryLine(); }
    bool purgeWithheld() const { return m_studio.purgeWithheld(); }
    QString purgeDayFilter() const { return m_studio.purgeDayFilter(); }
    QAbstractItemModel *purgeCandidates() const { return m_studio.purgeCandidates(); }

    QVariantList albumsList() const { return m_studio.albumsList(); }
    QString activeAlbumId() const { return m_studio.activeAlbumId(); }
    QString activeAlbumTitleLine() const { return m_studio.activeAlbumTitleLine(); }
    QString albumTargetLine() const { return m_studio.albumTargetLine(); }
    int activeAlbumTargetLength() const { return m_studio.activeAlbumTargetLength(); }
    QString albumDpiWarningLine() const { return m_studio.albumDpiWarningLine(); }
    QString albumExportStatusLine() const { return m_studio.albumExportStatusLine(); }
    QVariantList activeAlbumChapters() const { return m_studio.activeAlbumChapters(); }
    QAbstractItemModel *activeAlbumItems() const { return m_studio.activeAlbumItems(); }
    QString selectedPrintVendor() const { return m_studio.selectedPrintVendor(); }
    QString selectedPackVendor() const { return m_studio.selectedPackVendor(); }

    bool resurfacedAvailable() const { return m_studio.resurfacedAvailable(); }
    bool resurfacedPreview() const { return m_studio.resurfacedPreview(); }
    QString resurfacedHeadline() const { return m_studio.resurfacedHeadline(); }
    QString resurfacedSnippet() const { return m_studio.resurfacedSnippet(); }
    QString resurfacedHeroUrl() const { return m_studio.resurfacedHeroUrl(); }
    QString retroSpendText() const { return m_studio.retroSpendText(); }
    QString retroUnwornText() const { return m_studio.retroUnwornText(); }
    QString retroExcursionsText() const { return m_studio.retroExcursionsText(); }
    QString retroCabinText() const { return m_studio.retroCabinText(); }
    QString retroCashText() const { return m_studio.retroCashText(); }
    QString retroLessonsText() const { return m_studio.retroLessonsText(); }
    QString retroStatusLine() const { return m_studio.retroStatusLine(); }

    void setDriveBackup(DriveBackupController *backup);
    void setDriveSignIn(DriveSignIn *signIn);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void select(const QString &id);
    Q_INVOKABLE bool selectNeighbor(int delta);
    Q_INVOKABLE QString neighborSource(int delta) const;
    Q_INVOKABLE QString dayHeading(const QString &isoDay) const;
    Q_INVOKABLE void openDay(const QString &dayDate);
    void setLocation(LocationSource *location);
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void setKindFilter(const QString &kind);
    Q_INVOKABLE bool setSelectedCaption(const QString &text);
    Q_INVOKABLE void confirmTrashSelected();
    Q_INVOKABLE void restoreSelected();
    Q_INVOKABLE void openTrash();
    Q_INVOKABLE void closeTrash();
    Q_INVOKABLE void openConfirm();
    Q_INVOKABLE void closeConfirm();
    Q_INVOKABLE void setScope(const QString &scopeId);
    Q_INVOKABLE void toggleEnrollCandidate(const QString &captureId);
    Q_INVOKABLE bool enrollPersonFromCaptures(const QString &personId,
                                              const QStringList &captureIds);
    Q_INVOKABLE bool enrollSelectedCaptures(const QString &personId);
    Q_INVOKABLE void enrollPerson(const QString &userId, const QVariantList &photos);
    void enrollPerson(const QString &userId, const QVector<EnrollmentPhoto> &photos);
    Q_INVOKABLE void confirmMatch(const QString &faceId, const QString &userId);
    Q_INVOKABLE void confirmPersonMatch(const QString &captureId,
                                        const QString &faceId,
                                        const QString &userId);
    Q_INVOKABLE void findPerson(const QString &userId);
    Q_INVOKABLE void clearFind();
    Q_INVOKABLE void openTray();
    Q_INVOKABLE void closeTray();
    Q_INVOKABLE void openSearch();
    Q_INVOKABLE void closeSearch();
    Q_INVOKABLE void dismissBanner();
    Q_INVOKABLE void togglePreselect(const QString &id);
    Q_INVOKABLE void expandGroup(const QString &groupId);
    Q_INVOKABLE void approveDay(const QString &dayDate);
    Q_INVOKABLE void shareDay(const QString &dayDate);
    Q_INVOKABLE void chooseDay(const QString &id, const QString &dayDate);
    Q_INVOKABLE void useForNext(const QString &id, const QString &dayDate);

    Q_INVOKABLE void connectDrive();
    Q_INVOKABLE void notNow();

    // Journal invokables
    Q_INVOKABLE void selectJournalDay(const QString &dayDate);
    Q_INVOKABLE QString draftJournalForDay(const QString &dayDate);
    Q_INVOKABLE bool saveJournalForDay(const QString &dayDate, const QString &text);
    Q_INVOKABLE bool attachMemoryToOccasion(const QString &captureId, const QString &occasionId);
    Q_INVOKABLE QString occasionForMemory(const QString &captureId) const;
    Q_INVOKABLE QString adjustDayClockOffset(const QString &dayDate, int deltaMinutes);

    // Purge invokables
    Q_INVOKABLE void runPurgePass(const QString &dayDate = {}, bool overrideUnbacked = false);
    Q_INVOKABLE void togglePurgeCandidate(const QString &captureId);
    Q_INVOKABLE QString executePurge(bool overrideUnbacked = false);

    // Album & export invokables
    Q_INVOKABLE QString createAlbum(const QString &title,
                                    const QString &audience,
                                    const QString &subtitle = {});
    Q_INVOKABLE bool selectAlbum(const QString &albumId);
    Q_INVOKABLE bool deleteAlbum(const QString &albumId);
    Q_INVOKABLE bool setAlbumTargetLength(const QString &albumId, int targetLength);
    Q_INVOKABLE int autoPopulateAlbum(const QString &albumId);
    Q_INVOKABLE bool addAlbumItem(const QString &albumId, const QString &captureId);
    Q_INVOKABLE bool removeAlbumItem(const QString &albumId, const QString &captureId);
    Q_INVOKABLE bool moveAlbumItem(const QString &albumId, int fromIndex, int toIndex);
    Q_INVOKABLE bool setAlbumHero(const QString &albumId, const QString &captureId);
    Q_INVOKABLE bool updateAlbumChapter(const QString &albumId,
                                        const QString &dayDate,
                                        const QString &title,
                                        const QString &narrative);
    Q_INVOKABLE bool setClipTrim(const QString &albumId,
                                 const QString &captureId,
                                 int startMs,
                                 int endMs);
    Q_INVOKABLE void setPrintVendor(const QString &vendorId);
    Q_INVOKABLE void setPackVendor(const QString &vendorId);
    Q_INVOKABLE QStringList lowDpiWarnings(const QString &albumId,
                                           const QString &vendorId) const;
    Q_INVOKABLE bool exportPrintPdf(const QString &albumId,
                                    const QString &vendorId,
                                    const QString &outputPdfPath);
    Q_INVOKABLE bool exportEditorPack(const QString &albumId,
                                      const QString &vendorId,
                                      const QString &outputDirPath);
    Q_INVOKABLE bool exportWebAlbum(const QString &albumId,
                                    const QString &outputDirPath,
                                    int expiresDays = 30);
    Q_INVOKABLE bool revokeWebAlbum(const QString &albumId);
    Q_INVOKABLE bool exportActivePrintPdf();
    Q_INVOKABLE bool exportActiveEditorPack();
    Q_INVOKABLE bool exportActiveWebAlbum();
    Q_INVOKABLE bool revokeActiveWebAlbum();

    // Retrospective & 1-Year Resurfacing invokables
    Q_INVOKABLE void setAnniversaryPreview(bool enabled);
    Q_INVOKABLE bool saveRetrospective(const QString &spendReflection,
                                       const QString &unwornItemsNote,
                                       const QString &topExcursions,
                                       const QString &cabinVerdict,
                                       const QString &cashNote,
                                       const QString &lessonsLearned);
    Q_INVOKABLE bool useRetrospectiveNextTime(const QString &spendReflection,
                                              const QString &unwornItemsNote,
                                              const QString &topExcursions,
                                              const QString &cabinVerdict,
                                              const QString &cashNote,
                                              const QString &lessonsLearned);

    void setScreening(const ScreeningService *screening);
    static void setProductionScreening(const ScreeningService *screening);

signals:
    void itemsChanged();
    void kindFilterChanged();
    void screeningChanged();
    void shareDayRequested(const QString &dayDate);
    void trashChanged();
    void matchesChanged();
    void enrollCandidatesChanged();
    void trayChanged();
    void selectionChanged();
    void trashOpenChanged();
    void confirmOpenChanged();
    void scopeChanged();
    void bannerChanged();
    void trayOpenChanged();
    void searchOpenChanged();
    void voyageStatsChanged();
    void driveChanged();
    void journalChanged();
    void purgeChanged();
    void albumsChanged();
    void retroChanged();

private:
    friend class MemoriesListVM;
    friend class MemoryDetailVM;
    friend class MemoryOverlayState;
    friend class PeopleVM;
    friend class ReviewTrayVM;
    friend class VoyageStatsVM;
    friend class MemoriesBackupVM;
    friend class ShareGate;
    friend class MemoriesCopy;
    friend class MemoriesStudioVM;

    MemoriesListVM m_list;
    MemoryDetailVM m_detail;
    MemoryOverlayState m_overlay;
    PeopleVM m_people;
    ReviewTrayVM m_review;
    VoyageStatsVM m_voyage;
    MemoriesBackupVM m_backup;
    ShareGate m_share;
    MemoriesCopy m_copy;
    MemoriesStudioVM m_studio;

    CaptureIndex *m_index{nullptr};
    FaceIndex *m_faces{nullptr};
    CaptureController *m_capture{nullptr};
    LocationSource *m_location{nullptr};
    const ScreeningService *m_screening{nullptr};
    MemoryListModel m_items;
    MemoryListModel m_trash;
    MemoryListModel m_matches;
    MemoryListModel m_enrollCandidates;
    MemoryListModel m_tray;
    MemoryListModel m_journalCaptures;
    MemoryListModel m_purgeCandidates;
    MemoryListModel m_activeAlbumItems;
    QVector<ScanOffer> m_offers;
    QSet<QString> m_preselected;
    QSet<QString> m_expandedGroups;
    QString m_useForNextDay;
    int m_useForNextLeft{0};
    LibraryAccess m_access{LibraryAccess::Denied};
    bool m_pickerFallbackShown{false};
    QDate m_today;
    QDate m_bannerSeenDay;
    int m_bannerSeenCount{0};
    bool m_bannerVisible{false};
    BannerPolicy m_banner;
    QString m_selectedId;
    QString m_selectedCaption;
    QString m_selectedKind;
    QString m_selectedSource;
    QString m_selectedPoster;
    QString m_selectedTranscript;
    QString m_selectedDay;
    QString m_selectedWhen;
    QString m_selectedWhere;
    QString m_durationLine;
    QString m_trashLeaveLine;
    QString m_confidenceWord;
    QString m_reasonLine;
    QStringList m_dayChips;
    int m_groupExtraCount{0};
    bool m_trashOpen{false};
    bool m_confirmOpen{false};
    bool m_trayOpen{false};
    bool m_searchOpen{false};
    QString m_scopeName;
    QString m_findUserId;
    QString m_kindFilter;
    int m_capturedCount{0};
    ITripRepository *m_repo{nullptr};
    VoyageStatsService m_statsService;
    bool m_voyageStatsAvailable{false};
    QString m_voyageDistanceLine;
    QString m_voyageCountriesLine;
    QString m_voyageDurationLine;
    QString m_voyagePortSeaLine;
    QString m_voyageSpanLine;
    DriveBackupController *m_drive{nullptr};
    DriveSignIn *m_driveSignIn{nullptr};
};
