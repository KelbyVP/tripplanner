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

#include <QAbstractListModel>
#include <QDate>
#include <QObject>
#include <QQmlEngine>
#include <QSet>
#include <QString>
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
    // Take verbs are not the filter words. "Take photo" opens the camera;
    // "Photo" only narrows the library.
    Q_PROPERTY(QString takePhotoLabel READ takePhotoLabel CONSTANT)
    Q_PROPERTY(QString takeVideoLabel READ takeVideoLabel CONSTANT)
    Q_PROPERTY(QString takeVoiceLabel READ takeVoiceLabel CONSTANT)
    // Step 2: while recording, the Talk button becomes Stop + a timer. "Stop"
    // is a take verb, never the filter noun "Voice".
    Q_PROPERTY(QString stopLabel READ stopLabel CONSTANT)
    // Step 4: the library states, in one bind, that the pictures live only in
    // this app. A sentence, not a QML literal.
    Q_PROPERTY(QString localOnlyLine READ localOnlyLine CONSTANT)
    Q_PROPERTY(QString libraryLabel READ libraryLabel CONSTANT)
    Q_PROPERTY(QString backLabel READ backLabel CONSTANT)
    Q_PROPERTY(QString resetLabel READ resetLabel CONSTANT)
    Q_PROPERTY(QString noteLabel READ noteLabel CONSTANT)
    // Step 5: next/previous and the honest "no place name, no port day" line
    // are binds so a rename fails the word-budget gate instead of painting an
    // unknown string.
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
    // Brief 27 K2/K6/K7. The voyage retrospective reads the repository and
    // answers in finished display strings; QML computes nothing.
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
    // Product-spec 14.6. The Drive backup offer: two controls and the two
    // honest lines under them. Every one is a bind, so a rename fails the
    // word-budget gate instead of painting an unknown string, and not one of
    // them is a QML literal. Google Photos is not a choice and names no bind.
    Q_PROPERTY(QString connectDriveLabel READ connectDriveLabel CONSTANT)
    Q_PROPERTY(QString notNowLabel READ notNowLabel CONSTANT)
    Q_PROPERTY(QString noOffPhoneCopyLine READ noOffPhoneCopyLine CONSTANT)
    Q_PROPERTY(QString driveSpaceLine READ driveSpaceLine NOTIFY driveChanged)
    Q_PROPERTY(bool driveConnected READ driveConnected NOTIFY driveChanged)

public:
    explicit MemoriesViewModel(QObject *parent = nullptr,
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

    /// Brief 27 K4. The repository the stats read, installed by the Brief 14
    /// K26 cross-attach seam (`pointMemoriesAt`). A refresh on the repository
    /// recalculates; no repo, or days it cannot answer with, means no stats.
    void setTripRepository(ITripRepository *repo);

    QAbstractItemModel *items() const;
    QAbstractItemModel *trashItems() const;
    QAbstractItemModel *matches() const;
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

    /// Product-spec 14.6. The plan the offer decides with, and the sign-in
    /// seam that starts it. Neither is owned. Without a sign-in seam the
    /// offer starts nothing; without the plan a completed sign-in stores
    /// nothing - fail-closed in both directions.
    void setDriveBackup(DriveBackupController *backup);
    void setDriveSignIn(DriveSignIn *signIn);

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void select(const QString &id);
    Q_INVOKABLE bool selectNeighbor(int delta);
    Q_INVOKABLE QString neighborSource(int delta) const;
    Q_INVOKABLE QString dayHeading(const QString &isoDay) const;
    /// Real tap target for the day header title: open the first picture of that
    /// day. The header title is a control, not decoration.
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
    Q_INVOKABLE void enrollPerson(const QString &userId, const QVariantList &photos);
    void enrollPerson(const QString &userId, const QVector<EnrollmentPhoto> &photos);
    Q_INVOKABLE void confirmMatch(const QString &faceId, const QString &userId);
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
    /// Brief 19 K4 / PR 6. Ask the shell for the proposed-share gallery on one
    /// day. It refuses whenever the gate is shut, so a caller that never read
    /// `shareDayEnabled` cannot get past it either, and it refuses a day nobody
    /// named - an unnamed day would screen no row and paint an empty gallery,
    /// which reads as "nothing to worry about".
    Q_INVOKABLE void shareDay(const QString &dayDate);
    Q_INVOKABLE void chooseDay(const QString &id, const QString &dayDate);
    Q_INVOKABLE void useForNext(const QString &id, const QString &dayDate);

    /// Product-spec 14.6. The offer's Connect control: starts this scope's
    /// own Drive sign-in. The completion stores a `google_drive` target for
    /// this scope only - never a second traveler's.
    Q_INVOKABLE void connectDrive();
    /// The offer's Not now control: stores the decline (D26). The same two
    /// controls stay available, and connecting one's own account afterwards
    /// is a fresh decision that lifts the decline.
    Q_INVOKABLE void notNow();

    /// Brief 19 K4 / PR 6. The screening service, installed by the composition
    /// root. `Share this day with the trip` reads its readiness and nothing
    /// else: a bool set from outside would be a second author of the one
    /// statement this brief allows only the classifier to make.
    void setScreening(const ScreeningService *screening);

    /// The screening service the production composition root owns, installed
    /// once in `app/main.cpp` and applied by `create`. It mirrors
    /// ScreeningViewModel::setProductionParts, which is the same seam for the
    /// gallery: the two singletons must read one classifier, or the control and
    /// the page it opens could disagree about whether the app can judge at all.
    static void setProductionScreening(const ScreeningService *screening);

signals:
    void itemsChanged();
    void kindFilterChanged();
    void screeningChanged();
    /// The shell opens the gallery. This ViewModel knows no pages.
    void shareDayRequested(const QString &dayDate);
    void trashChanged();
    void matchesChanged();
    void trayChanged();
    void selectionChanged();
    void trashOpenChanged();
    void confirmOpenChanged();
    void scopeChanged();
    void bannerChanged();
    void trayOpenChanged();
    void searchOpenChanged();
    /// Brief 27 K1. One signal behind every voyage line: the card is visible
    /// when voyageStatsAvailable turns true and nothing else changes shape.
    void voyageStatsChanged();
    /// One signal behind the Drive offer's state: connected, and the space
    /// line the report answers with.
    void driveChanged();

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

    MemoriesListVM m_list;
    MemoryDetailVM m_detail;
    MemoryOverlayState m_overlay;
    PeopleVM m_people;
    ReviewTrayVM m_review;
    VoyageStatsVM m_voyage;
    MemoriesBackupVM m_backup;
    ShareGate m_share;
    MemoriesCopy m_copy;

    CaptureIndex *m_index{nullptr};
    FaceIndex *m_faces{nullptr};
    CaptureController *m_capture{nullptr};
    LocationSource *m_location{nullptr};
    const ScreeningService *m_screening{nullptr};
    MemoryListModel m_items;
    MemoryListModel m_trash;
    MemoryListModel m_matches;
    MemoryListModel m_tray;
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
    // Brief 27 PR 1. The repository behind the voyage retrospective and the
    // display strings it last answered with. Empty lines + available false is
    // the honest answer whenever the repository cannot name the voyage.
    ITripRepository *m_repo{nullptr};
    VoyageStatsService m_statsService;
    bool m_voyageStatsAvailable{false};
    QString m_voyageDistanceLine;
    QString m_voyageCountriesLine;
    QString m_voyageDurationLine;
    QString m_voyagePortSeaLine;
    QString m_voyageSpanLine;
    // Product-spec 14.6. The backup plan and the sign-in seam behind the
    // Drive offer. Neither is owned; both default to null, and every offer
    // verb fails closed without them.
    DriveBackupController *m_drive{nullptr};
    DriveSignIn *m_driveSignIn{nullptr};
};
