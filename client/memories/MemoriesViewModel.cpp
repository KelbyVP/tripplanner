#include "memories/MemoriesViewModel.h"
#include "QmlSingleton.h"
#include "SessionInstall.h"
#include "capture/LocationSource.h"

#include "ITripRepository.h"
#include "capture/CaptureController.h"
#include "faces/FaceSignature.h"
#include "platform/IPlatformServices.h"
#include "screening/ScreeningService.h"

#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QLocale>
#include <QPointer>
#include <QUrl>
#include <QVariantMap>

#include <algorithm>

MemoryListModel::MemoryListModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void MemoryListModel::setRows(const QVector<MemoryRowView> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int MemoryListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant MemoryListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
        return {};
    const MemoryRowView &row = m_rows.at(index.row());
    switch (role) {
    case IdRole:
        return row.id;
    case KindRole:
        return row.kind;
    case SourceRole:
        return row.source;
    case PosterRole:
        return row.poster;
    case FileUrlRole:
        return row.fileUrl;
    case TranscriptRole:
        return row.transcript;
    case CaptionRole:
        return row.caption;
    case DayDateRole:
        return row.dayDate;
    case ShipTimeRole:
        return row.shipTime;
    case KindLabelRole:
        return row.kindLabel;
    case DurationLineRole:
        return row.durationLine;
    case IsHeaderRole:
        return row.isHeader;
    case IsTrashRole:
        return row.isTrash;
    case TrashLeaveLineRole:
        return row.trashLeaveLine;
    case PreselectedRole:
        return row.preselected;
    case GroupIdRole:
        return row.groupId;
    case GroupExtraCountRole:
        return row.groupExtraCount;
    case GroupExtraLineRole:
        return row.groupExtraLine;
    case NeedsDayRole:
        return row.needsDay;
    case ConfidenceWordRole:
        return row.confidenceWord;
    case ReasonLineRole:
        return row.reasonLine;
    case DayChipsRole:
        return row.dayChips;
    case PlainDaysRole:
        return row.plainDays;
    case WhenLineRole:
        return row.whenLine;
    case PlaceLineRole:
        return row.placeLine;
    default:
        return {};
    }
}

QHash<int, QByteArray> MemoryListModel::roleNames() const
{
    return {
        {IdRole, "id"},
        {KindRole, "kind"},
        {SourceRole, "source"},
        {PosterRole, "poster"},
        {FileUrlRole, "fileUrl"},
        {TranscriptRole, "transcript"},
        {CaptionRole, "caption"},
        {DayDateRole, "dayDate"},
        {ShipTimeRole, "shipTime"},
        {KindLabelRole, "kindLabel"},
        {DurationLineRole, "durationLine"},
        {IsHeaderRole, "isHeader"},
        {IsTrashRole, "isTrash"},
        {TrashLeaveLineRole, "trashLeaveLine"},
        {PreselectedRole, "preselected"},
        {GroupIdRole, "groupId"},
        {GroupExtraCountRole, "groupExtraCount"},
        {GroupExtraLineRole, "groupExtraLine"},
        {NeedsDayRole, "needsDay"},
        {ConfidenceWordRole, "confidenceWord"},
        {ReasonLineRole, "reasonLine"},
        {DayChipsRole, "dayChips"},
        {PlainDaysRole, "plainDays"},
        {WhenLineRole, "whenLine"},
        {PlaceLineRole, "placeLine"},
    };
}

MemoriesViewModel::MemoriesViewModel(QObject *parent, const IClock &clock)
    : QObject(parent)
    , m_list(*this)
    , m_detail(*this)
    , m_overlay(*this)
    , m_people(*this)
    , m_review(*this)
    , m_voyage(*this)
    , m_backup(*this)
    , m_share(*this)
    , m_copy(*this)
    , m_studio(*this)
    , m_items(this)
    , m_trash(this)
    , m_matches(this)
    , m_enrollCandidates(this)
    , m_tray(this)
    , m_journalCaptures(this)
    , m_purgeCandidates(this)
    , m_activeAlbumItems(this)
    , m_today(clock.wallNow().date())
{
}

namespace {
MemoriesViewModel *g_memoriesSingleton = nullptr;
} // namespace

MemoriesViewModel *MemoriesViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<MemoriesViewModel>(engine, [] {
        auto *instance = new MemoriesViewModel(nullptr);
        g_memoriesSingleton = instance;
        instance->setScreening(ShareGate::production());
        SessionInstall::fire(instance);
        return instance;
    });
}

void MemoriesViewModel::setProductionScreening(const ScreeningService *screening)
{
    ShareGate::setProduction(screening);
    if (g_memoriesSingleton)
        g_memoriesSingleton->setScreening(screening);
}

void MemoriesViewModel::setIndex(CaptureIndex *index) { m_list.setIndex(index); }
void MemoriesViewModel::setFaceIndex(FaceIndex *faces) { m_people.setFaceIndex(faces); }
void MemoriesViewModel::setCapture(CaptureController *capture) { m_review.setCapture(capture); }
void MemoriesViewModel::setOffers(const QVector<ScanOffer> &offers) { m_review.setOffers(offers); }
void MemoriesViewModel::setLibraryAccess(LibraryAccess access) { m_review.setLibraryAccess(access); }
void MemoriesViewModel::setToday(const QDate &today) { m_review.setToday(today); }
void MemoriesViewModel::setStorageDir(const QString &dir) { m_studio.setStorageDir(dir); }
void MemoriesViewModel::setTripRepository(ITripRepository *repo) { m_voyage.setTripRepository(repo); }

QString MemoriesViewModel::voyageHeaderTitle() const { return m_voyage.voyageHeaderTitle(); }
QString MemoriesViewModel::metricSailedLabel() const { return m_voyage.metricSailedLabel(); }
QString MemoriesViewModel::metricCountriesLabel() const { return m_voyage.metricCountriesLabel(); }
QString MemoriesViewModel::metricDaysLabel() const { return m_voyage.metricDaysLabel(); }
QString MemoriesViewModel::metricPortsLabel() const { return m_voyage.metricPortsLabel(); }

QAbstractItemModel *MemoriesViewModel::items() const { return m_list.items(); }
QAbstractItemModel *MemoriesViewModel::trashItems() const { return m_list.trashItems(); }
QAbstractItemModel *MemoriesViewModel::matches() const { return m_people.matches(); }
QAbstractItemModel *MemoriesViewModel::enrollCandidates() const { return m_people.enrollCandidates(); }
QAbstractItemModel *MemoriesViewModel::tray() const { return m_review.tray(); }
bool MemoriesViewModel::hasItems() const { return m_list.hasItems(); }
int MemoriesViewModel::count() const { return m_list.count(); }
int MemoriesViewModel::trashCount() const { return m_list.trashCount(); }
QString MemoriesViewModel::emptyLine() const { return m_list.emptyLine(); }
QString MemoriesViewModel::filterEmptyLine() const { return m_list.filterEmptyLine(); }
QString MemoriesViewModel::trashLabel() const { return m_list.trashLabel(); }
QString MemoriesViewModel::keepLabel() const { return m_copy.keepLabel(); }
QString MemoriesViewModel::trashAction() const { return m_copy.trashAction(); }
QString MemoriesViewModel::confirmLabel() const { return m_copy.confirmLabel(); }
QString MemoriesViewModel::restoreLabel() const { return m_copy.restoreLabel(); }
QString MemoriesViewModel::captionLabel() const { return m_copy.captionLabel(); }
QString MemoriesViewModel::photoLabel() const { return m_copy.photoLabel(); }
QString MemoriesViewModel::addPhotosLabel() const { return m_copy.addPhotosLabel(); }
QString MemoriesViewModel::videoLabel() const { return m_copy.videoLabel(); }
QString MemoriesViewModel::voiceLabel() const { return m_copy.voiceLabel(); }
QString MemoriesViewModel::takePhotoLabel() const { return m_copy.takePhotoLabel(); }
QString MemoriesViewModel::takeVideoLabel() const { return m_copy.takeVideoLabel(); }
QString MemoriesViewModel::takeVoiceLabel() const { return m_copy.takeVoiceLabel(); }
QString MemoriesViewModel::stopLabel() const { return m_copy.stopLabel(); }
QString MemoriesViewModel::localOnlyLine() const { return m_copy.localOnlyLine(); }
QString MemoriesViewModel::libraryLabel() const { return m_copy.libraryLabel(); }
QString MemoriesViewModel::backLabel() const { return m_copy.backLabel(); }
QString MemoriesViewModel::resetLabel() const { return m_copy.resetLabel(); }
QString MemoriesViewModel::noteLabel() const { return m_copy.noteLabel(); }
QString MemoriesViewModel::nextLabel() const { return m_copy.nextLabel(); }
QString MemoriesViewModel::previousLabel() const { return m_copy.previousLabel(); }
QString MemoriesViewModel::placeUnknownLine() const { return m_copy.placeUnknownLine(); }
QString MemoriesViewModel::doneLabel() const { return m_copy.doneLabel(); }
QString MemoriesViewModel::allLabel() const { return m_copy.allLabel(); }
void MemoriesViewModel::setKindFilter(const QString &kind) { m_list.setKindFilter(kind); }
QString MemoriesViewModel::scopeLabel() const { return m_copy.scopeLabel(); }
QString MemoriesViewModel::enrollLabel() const { return m_copy.enrollLabel(); }
QString MemoriesViewModel::enrollPromptLine() const { return m_copy.enrollPromptLine(); }
QString MemoriesViewModel::confirmMatchLabel() const { return m_copy.confirmMatchLabel(); }
QString MemoriesViewModel::noMatchLine() const { return m_people.noMatchLine(); }
QString MemoriesViewModel::enrollStatusLine() const { return m_people.enrollStatusLine(); }
int MemoriesViewModel::selectedEnrollCount() const { return m_people.selectedEnrollCount(); }
QStringList MemoriesViewModel::selectedEnrollIds() const { return m_people.selectedEnrollIds(); }
int MemoriesViewModel::pendingCount() const { return m_review.pendingCount(); }
QString MemoriesViewModel::pendingBadge() const { return m_review.pendingBadge(); }
QString MemoriesViewModel::bannerLine() const { return m_copy.bannerLine(); }
QString MemoriesViewModel::approveDayLabel() const { return m_copy.approveDayLabel(); }
QString MemoriesViewModel::chooseDayLabel() const { return m_copy.chooseDayLabel(); }
QString MemoriesViewModel::shareDayLabel() const { return m_share.shareDayLabel(); }
bool MemoriesViewModel::shareDayEnabled() const { return m_share.shareDayEnabled(); }
QString MemoriesViewModel::shareDayBlockedLine() const { return m_share.shareDayBlockedLine(); }
QString MemoriesViewModel::needsDayLabel() const { return m_copy.needsDayLabel(); }
QString MemoriesViewModel::pickerFallbackLine() const { return m_review.pickerFallbackLine(); }
QString MemoriesViewModel::useForNextLabel() const { return m_copy.useForNextLabel(); }
QString MemoriesViewModel::connectDriveLabel() const { return m_backup.connectDriveLabel(); }
QString MemoriesViewModel::notNowLabel() const { return m_backup.notNowLabel(); }
QString MemoriesViewModel::noOffPhoneCopyLine() const { return m_backup.noOffPhoneCopyLine(); }
bool MemoriesViewModel::driveConnected() const { return m_backup.driveConnected(); }
QString MemoriesViewModel::driveSpaceLine() const { return m_backup.driveSpaceLine(); }
QString MemoriesViewModel::trashWarningLine() const { return m_overlay.trashWarningLine(); }

void MemoriesViewModel::setDriveBackup(DriveBackupController *backup) { m_backup.setDriveBackup(backup); }
void MemoriesViewModel::setDriveSignIn(DriveSignIn *signIn) { m_backup.setDriveSignIn(signIn); }
void MemoriesViewModel::connectDrive() { m_backup.connectDrive(); }
void MemoriesViewModel::notNow() { m_backup.notNow(); }

void MemoriesViewModel::refresh() { m_list.refresh(); }
bool MemoriesViewModel::selectNeighbor(int delta) { return m_detail.selectNeighbor(delta); }
QString MemoriesViewModel::neighborSource(int delta) const { return m_detail.neighborSource(delta); }
QString MemoriesViewModel::dayHeading(const QString &isoDay) const { return m_list.dayHeading(isoDay); }
void MemoriesViewModel::openDay(const QString &dayDate) { m_list.openDay(dayDate); }
void MemoriesViewModel::setLocation(LocationSource *location) { m_detail.setLocation(location); }
void MemoriesViewModel::select(const QString &id) { m_detail.select(id); }
void MemoriesViewModel::clearSelection() { m_detail.clearSelection(); }
bool MemoriesViewModel::setSelectedCaption(const QString &text) { return m_detail.setSelectedCaption(text); }
void MemoriesViewModel::confirmTrashSelected() { m_overlay.confirmTrashSelected(); }
void MemoriesViewModel::restoreSelected() { m_overlay.restoreSelected(); }
void MemoriesViewModel::openTrash() { m_overlay.openTrash(); }
void MemoriesViewModel::closeTrash() { m_overlay.closeTrash(); }
void MemoriesViewModel::openConfirm() { m_overlay.openConfirm(); }
void MemoriesViewModel::closeConfirm() { m_overlay.closeConfirm(); }
void MemoriesViewModel::setScope(const QString &scopeId) { m_people.setScope(scopeId); }
void MemoriesViewModel::toggleEnrollCandidate(const QString &captureId) { m_people.toggleEnrollCandidate(captureId); }
bool MemoriesViewModel::enrollPersonFromCaptures(const QString &personId, const QStringList &captureIds)
{
    return m_people.enrollPersonFromCaptures(personId, captureIds);
}
bool MemoriesViewModel::enrollSelectedCaptures(const QString &personId)
{
    return m_people.enrollSelectedCaptures(personId);
}
void MemoriesViewModel::enrollPerson(const QString &userId, const QVariantList &photos) { m_people.enrollPerson(userId, photos); }
void MemoriesViewModel::enrollPerson(const QString &userId, const QVector<EnrollmentPhoto> &photos) { m_people.enrollPerson(userId, photos); }
void MemoriesViewModel::confirmMatch(const QString &faceId, const QString &userId) { m_people.confirmMatch(faceId, userId); }
void MemoriesViewModel::confirmPersonMatch(const QString &captureId, const QString &faceId, const QString &userId)
{
    m_people.confirmPersonMatch(captureId, faceId, userId);
}
void MemoriesViewModel::findPerson(const QString &userId) { m_people.findPerson(userId); }
void MemoriesViewModel::clearFind() { m_people.clearFind(); }
void MemoriesViewModel::openTray() { m_review.openTray(); }
void MemoriesViewModel::closeTray() { m_review.closeTray(); }
void MemoriesViewModel::openSearch() { m_overlay.openSearch(); }
void MemoriesViewModel::closeSearch() { m_overlay.closeSearch(); }
void MemoriesViewModel::dismissBanner() { m_review.dismissBanner(); }
void MemoriesViewModel::togglePreselect(const QString &id) { m_review.togglePreselect(id); }
void MemoriesViewModel::expandGroup(const QString &groupId) { m_review.expandGroup(groupId); }
void MemoriesViewModel::approveDay(const QString &dayDate) { m_review.approveDay(dayDate); }
void MemoriesViewModel::setScreening(const ScreeningService *screening) { m_share.setScreening(screening); }
void MemoriesViewModel::shareDay(const QString &dayDate) { m_share.shareDay(dayDate); }
void MemoriesViewModel::chooseDay(const QString &id, const QString &dayDate) { m_review.chooseDay(id, dayDate); }
void MemoriesViewModel::useForNext(const QString &id, const QString &dayDate) { m_review.useForNext(id, dayDate); }

void MemoriesViewModel::selectJournalDay(const QString &dayDate) { m_studio.selectJournalDay(dayDate); }
QString MemoriesViewModel::draftJournalForDay(const QString &dayDate) { return m_studio.draftJournalForDay(dayDate); }
bool MemoriesViewModel::saveJournalForDay(const QString &dayDate, const QString &text) { return m_studio.saveJournalForDay(dayDate, text); }
bool MemoriesViewModel::attachMemoryToOccasion(const QString &captureId, const QString &occasionId)
{
    return m_studio.attachMemoryToOccasion(captureId, occasionId);
}
QString MemoriesViewModel::occasionForMemory(const QString &captureId) const { return m_studio.occasionForMemory(captureId); }
QString MemoriesViewModel::adjustDayClockOffset(const QString &dayDate, int deltaMinutes)
{
    return m_studio.adjustDayClockOffset(dayDate, deltaMinutes);
}

void MemoriesViewModel::runPurgePass(const QString &dayDate, bool overrideUnbacked)
{
    m_studio.runPurgePass(dayDate, overrideUnbacked);
}
void MemoriesViewModel::togglePurgeCandidate(const QString &captureId) { m_studio.togglePurgeCandidate(captureId); }
QString MemoriesViewModel::executePurge(bool overrideUnbacked) { return m_studio.executePurge(overrideUnbacked); }

QString MemoriesViewModel::createAlbum(const QString &title, const QString &audience, const QString &subtitle)
{
    return m_studio.createAlbum(title, audience, subtitle);
}
bool MemoriesViewModel::selectAlbum(const QString &albumId) { return m_studio.selectAlbum(albumId); }
bool MemoriesViewModel::deleteAlbum(const QString &albumId) { return m_studio.deleteAlbum(albumId); }
bool MemoriesViewModel::setAlbumTargetLength(const QString &albumId, int targetLength)
{
    return m_studio.setAlbumTargetLength(albumId, targetLength);
}
int MemoriesViewModel::autoPopulateAlbum(const QString &albumId) { return m_studio.autoPopulateAlbum(albumId); }
bool MemoriesViewModel::addAlbumItem(const QString &albumId, const QString &captureId)
{
    return m_studio.addAlbumItem(albumId, captureId);
}
bool MemoriesViewModel::removeAlbumItem(const QString &albumId, const QString &captureId)
{
    return m_studio.removeAlbumItem(albumId, captureId);
}
bool MemoriesViewModel::moveAlbumItem(const QString &albumId, int fromIndex, int toIndex)
{
    return m_studio.moveAlbumItem(albumId, fromIndex, toIndex);
}
bool MemoriesViewModel::setAlbumHero(const QString &albumId, const QString &captureId)
{
    return m_studio.setAlbumHero(albumId, captureId);
}
bool MemoriesViewModel::updateAlbumChapter(const QString &albumId,
                                           const QString &dayDate,
                                           const QString &title,
                                           const QString &narrative)
{
    return m_studio.updateAlbumChapter(albumId, dayDate, title, narrative);
}
bool MemoriesViewModel::setClipTrim(const QString &albumId,
                                    const QString &captureId,
                                    int startMs,
                                    int endMs)
{
    return m_studio.setClipTrim(albumId, captureId, startMs, endMs);
}
void MemoriesViewModel::setPrintVendor(const QString &vendorId) { m_studio.setPrintVendor(vendorId); }
void MemoriesViewModel::setPackVendor(const QString &vendorId) { m_studio.setPackVendor(vendorId); }
QStringList MemoriesViewModel::lowDpiWarnings(const QString &albumId, const QString &vendorId) const
{
    return m_studio.lowDpiWarnings(albumId, vendorId);
}
bool MemoriesViewModel::exportPrintPdf(const QString &albumId,
                                       const QString &vendorId,
                                       const QString &outputPdfPath)
{
    return m_studio.exportPrintPdf(albumId, vendorId, outputPdfPath);
}
bool MemoriesViewModel::exportEditorPack(const QString &albumId,
                                         const QString &vendorId,
                                         const QString &outputDirPath)
{
    return m_studio.exportEditorPack(albumId, vendorId, outputDirPath);
}
bool MemoriesViewModel::exportWebAlbum(const QString &albumId,
                                       const QString &outputDirPath,
                                       int expiresDays)
{
    return m_studio.exportWebAlbum(albumId, outputDirPath, expiresDays);
}
bool MemoriesViewModel::revokeWebAlbum(const QString &albumId) { return m_studio.revokeWebAlbum(albumId); }
bool MemoriesViewModel::exportActivePrintPdf() { return m_studio.exportActivePrintPdf(); }
bool MemoriesViewModel::exportActiveEditorPack() { return m_studio.exportActiveEditorPack(); }
bool MemoriesViewModel::exportActiveWebAlbum() { return m_studio.exportActiveWebAlbum(); }
bool MemoriesViewModel::revokeActiveWebAlbum() { return m_studio.revokeActiveWebAlbum(); }

void MemoriesViewModel::setAnniversaryPreview(bool enabled) { m_studio.setAnniversaryPreview(enabled); }
bool MemoriesViewModel::saveRetrospective(const QString &spendReflection,
                                          const QString &unwornItemsNote,
                                          const QString &topExcursions,
                                          const QString &cabinVerdict,
                                          const QString &cashNote,
                                          const QString &lessonsLearned)
{
    return m_studio.saveRetrospective(spendReflection,
                                      unwornItemsNote,
                                      topExcursions,
                                      cabinVerdict,
                                      cashNote,
                                      lessonsLearned);
}
bool MemoriesViewModel::useRetrospectiveNextTime(const QString &spendReflection,
                                                 const QString &unwornItemsNote,
                                                 const QString &topExcursions,
                                                 const QString &cabinVerdict,
                                                 const QString &cashNote,
                                                 const QString &lessonsLearned)
{
    return m_studio.useRetrospectiveNextTime(spendReflection,
                                             unwornItemsNote,
                                             topExcursions,
                                             cabinVerdict,
                                             cashNote,
                                             lessonsLearned);
}
