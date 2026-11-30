#include "memories/MemoriesViewModel.h"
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

QString whenStamp(const QString &iso, const QString &pattern);

namespace {

MemoriesViewModel::CreateAttach g_createAttach = nullptr;
const ScreeningService *g_productionScreening = nullptr;

QString wordCountEmpty()
{
    return QStringLiteral("Nothing captured.");
}

bool isIsoDay(const QString &dayDate)
{
    return dayDate.size() == 10 && QDate::fromString(dayDate, Qt::ISODate).isValid();
}

} // namespace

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
    , m_items(this)
    , m_trash(this)
    , m_matches(this)
    , m_tray(this)
    , m_today(clock.wallNow().date())
{
}

MemoriesViewModel *MemoriesViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    static MemoriesViewModel *instance = nullptr;
    if (!instance) {
        instance = new MemoriesViewModel(nullptr);
        instance->setScreening(g_productionScreening);
        if (g_createAttach)
            g_createAttach(instance);
    }
    QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
    return instance;
}

void MemoriesViewModel::setCreateAttach(CreateAttach fn)
{
    g_createAttach = fn;
}

void MemoriesViewModel::setProductionScreening(const ScreeningService *screening)
{
    g_productionScreening = screening;
}

void MemoriesViewModel::setIndex(CaptureIndex *index)
{
    if (m_index == index)
        return;
    m_index = index;
    rebuild();
}

void MemoriesViewModel::setFaceIndex(FaceIndex *faces)
{
    if (m_faces == faces)
        return;
    m_faces = faces;
    emit matchesChanged();
}

void MemoriesViewModel::setCapture(CaptureController *capture)
{
    m_capture = capture;
    if (m_capture)
        setOffers(m_capture->rankedOffers());
}

void MemoriesViewModel::setOffers(const QVector<ScanOffer> &offers)
{
    m_offers = offers;
    if (m_preselected.isEmpty()) {
        for (const ScanOffer &offer : m_offers) {
            if (offer.group.ids.size() <= 1)
                m_preselected.insert(offer.key);
            else if (!offer.group.suggestedId.isEmpty())
                m_preselected.insert(offer.group.suggestedId);
            else if (!offer.suggestion.suggestedId.isEmpty())
                m_preselected.insert(offer.suggestion.suggestedId);
        }
    }
    rebuildTray();
}

void MemoriesViewModel::setLibraryAccess(LibraryAccess access)
{
    m_access = access;
    emit trayChanged();
}

void MemoriesViewModel::setToday(const QDate &today)
{
    m_today = today;
    rebuildTray();
}

void MemoriesViewModel::setTripRepository(ITripRepository *repo)
{
    // Brief 27 K4. The same seam Today and Leave-by use: one repository, its
    // refresh recalculating the answer. An old repository is disconnected
    // first so a dead session can never repaint this tab.
    if (m_repo != repo) {
        if (m_repo)
            QObject::disconnect(&m_repo->notifier(), nullptr, this, nullptr);
        m_repo = repo;
        if (m_repo) {
            QObject::connect(&m_repo->notifier(), &TripRepositorySignals::changed,
                             this, &MemoriesViewModel::updateVoyageStats);
        }
    }
    updateVoyageStats();
}

void MemoriesViewModel::updateVoyageStats()
{
    // Brief 27 K3. No repository, or a calendar with no days, is no card at
    // all: every line goes empty rather than repeating a stale answer.
    const QVector<DayRow> days = m_repo ? m_repo->days() : QVector<DayRow>{};
    if (days.isEmpty()) {
        m_voyageStatsAvailable = false;
        m_voyageDistanceLine.clear();
        m_voyageCountriesLine.clear();
        m_voyageDurationLine.clear();
        m_voyagePortSeaLine.clear();
        m_voyageSpanLine.clear();
        emit voyageStatsChanged();
        return;
    }

    const VoyageStats stats = m_statsService.calculateStats(days);
    m_voyageStatsAvailable = true;
    if (stats.totalDistanceNauticalMiles <= 0) {
        // Brief 27 K6. No leg to claim is a dash, never a zero.
        m_voyageDistanceLine = QStringLiteral("\u2014");
    } else {
        m_voyageDistanceLine = QStringLiteral("%1 nm")
                                   .arg(QLocale().toString(stats.totalDistanceNauticalMiles));
    }
    m_voyageCountriesLine = QString::number(stats.uniqueCountriesCount);
    m_voyageDurationLine = QStringLiteral("%1 days").arg(stats.voyageDurationDays);
    m_voyagePortSeaLine = QStringLiteral("%1 ports \u00B7 %2 sea")
                              .arg(stats.portDaysCount)
                              .arg(stats.seaDaysCount);
    if (!stats.mostWesternPort.isEmpty() && !stats.mostEasternPort.isEmpty()
        && stats.mostWesternPort != stats.mostEasternPort) {
        // Brief 27 K7. The crossing reads west to east.
        m_voyageSpanLine = QStringLiteral("%1 \u2192 %2")
                               .arg(stats.mostWesternPort, stats.mostEasternPort);
    } else {
        m_voyageSpanLine.clear();
    }
    emit voyageStatsChanged();
}

QString MemoriesViewModel::voyageHeaderTitle() const
{
    return QStringLiteral("Voyage Retrospective");
}

QString MemoriesViewModel::metricSailedLabel() const
{
    return QStringLiteral("Sailed");
}

QString MemoriesViewModel::metricCountriesLabel() const
{
    return QStringLiteral("Countries");
}

QString MemoriesViewModel::metricDaysLabel() const
{
    return QStringLiteral("Transatlantic");
}

QString MemoriesViewModel::metricPortsLabel() const
{
    return QStringLiteral("Calls & Sea");
}

QAbstractItemModel *MemoriesViewModel::items() const
{
    return const_cast<MemoryListModel *>(&m_items);
}

QAbstractItemModel *MemoriesViewModel::trashItems() const
{
    return const_cast<MemoryListModel *>(&m_trash);
}

QAbstractItemModel *MemoriesViewModel::matches() const
{
    return const_cast<MemoryListModel *>(&m_matches);
}

QAbstractItemModel *MemoriesViewModel::tray() const
{
    return const_cast<MemoryListModel *>(&m_tray);
}

bool MemoriesViewModel::hasItems() const
{
    return count() > 0;
}

int MemoriesViewModel::count() const
{
    int n = 0;
    for (const MemoryRowView &row : m_items.rows()) {
        if (!row.isHeader)
            ++n;
    }
    return n;
}

int MemoriesViewModel::trashCount() const
{
    int n = 0;
    for (const MemoryRowView &row : m_trash.rows()) {
        if (!row.isHeader)
            ++n;
    }
    return n;
}

QString MemoriesViewModel::emptyLine() const
{
    return m_capturedCount == 0 ? wordCountEmpty() : QString();
}

QString MemoriesViewModel::filterEmptyLine() const
{
    if (m_capturedCount > 0 && count() == 0)
        return QStringLiteral("Nothing in this view.");
    return {};
}

QString MemoriesViewModel::trashLabel() const
{
    return trashCount() > 0 ? QStringLiteral("Trash") : QString();
}

QString MemoriesViewModel::keepLabel() const
{
    return QStringLiteral("Keep");
}

QString MemoriesViewModel::trashAction() const
{
    return QStringLiteral("Trash");
}

QString MemoriesViewModel::confirmLabel() const
{
    return QStringLiteral("Confirm");
}

QString MemoriesViewModel::restoreLabel() const
{
    return QStringLiteral("Restore");
}

QString MemoriesViewModel::captionLabel() const
{
    return QStringLiteral("Add a label");
}

QString MemoriesViewModel::photoLabel() const
{
    return QStringLiteral("Photo");
}

QString MemoriesViewModel::addPhotosLabel() const
{
    return QStringLiteral("Add photos");
}

QString MemoriesViewModel::videoLabel() const
{
    return QStringLiteral("Video");
}

QString MemoriesViewModel::voiceLabel() const
{
    return QStringLiteral("Voice");
}

QString MemoriesViewModel::takePhotoLabel() const
{
    return QStringLiteral("Take photo");
}

QString MemoriesViewModel::takeVideoLabel() const
{
    return QStringLiteral("Take video");
}

QString MemoriesViewModel::takeVoiceLabel() const
{
    return QStringLiteral("Talk");
}

QString MemoriesViewModel::stopLabel() const
{
    return QStringLiteral("Stop");
}

QString MemoriesViewModel::localOnlyLine() const
{
    return QStringLiteral("Pictures live only in this app");
}

QString MemoriesViewModel::libraryLabel() const
{
    return QStringLiteral("Library");
}

QString MemoriesViewModel::backLabel() const
{
    return QStringLiteral("Back");
}

QString MemoriesViewModel::resetLabel() const
{
    return QStringLiteral("Reset");
}

QString MemoriesViewModel::noteLabel() const
{
    return QStringLiteral("Note");
}

QString MemoriesViewModel::nextLabel() const
{
    return QStringLiteral("Next");
}

QString MemoriesViewModel::previousLabel() const
{
    return QStringLiteral("Previous");
}

QString MemoriesViewModel::placeUnknownLine() const
{
    return QStringLiteral("Place unknown");
}

QString MemoriesViewModel::doneLabel() const
{
    return QStringLiteral("Done");
}

QString MemoriesViewModel::allLabel() const
{
    return QStringLiteral("All");
}

void MemoriesViewModel::setKindFilter(const QString &kind)
{
    const QString next = kind.trimmed();
    if (next == m_kindFilter)
        return;
    if (!next.isEmpty() && next != QLatin1String("photo") && next != QLatin1String("video")
        && next != QLatin1String("voice") && next != QLatin1String("note")) {
        return;
    }
    m_kindFilter = next;
    emit kindFilterChanged();
    rebuild();
}

QString MemoriesViewModel::scopeLabel() const
{
    return QStringLiteral("Scope");
}

QString MemoriesViewModel::enrollLabel() const
{
    return QStringLiteral("Enroll");
}

QString MemoriesViewModel::enrollPromptLine() const
{
    return QStringLiteral("Pick five photos.");
}

QString MemoriesViewModel::confirmMatchLabel() const
{
    return QStringLiteral("Correct");
}

QString MemoriesViewModel::noMatchLine() const
{
    if (m_findUserId.isEmpty())
        return {};
    return m_matches.rowCount() == 0 ? QStringLiteral("Nobody matched.") : QString();
}

int MemoriesViewModel::pendingCount() const
{
    return m_offers.size();
}

QString MemoriesViewModel::pendingBadge() const
{
    const int n = pendingCount();
    return n > 0 ? QString::number(n) : QString();
}

QString MemoriesViewModel::bannerLine() const
{
    return QStringLiteral("New photos to review.");
}

QString MemoriesViewModel::approveDayLabel() const
{
    return QStringLiteral("Approve day");
}

QString MemoriesViewModel::chooseDayLabel() const
{
    return QStringLiteral("Choose a day");
}

QString MemoriesViewModel::shareDayLabel() const
{
    return QStringLiteral("Share this day with the trip");
}

bool MemoriesViewModel::shareDayEnabled() const
{
    // Brief 19 K4. One question, asked of the classifier through the service
    // that mirrors it (K7). There is no second condition here and no local
    // override: the control is live exactly when the app can actually judge
    // what it is about to propose.
    return m_screening && m_screening->ready();
}

QString MemoriesViewModel::shareDayBlockedLine() const
{
    // Silent once the control works. The same four words otherwise - the line
    // was true before a model existed and is still true on a build without one.
    if (shareDayEnabled())
        return {};
    return QStringLiteral("Screening is not ready.");
}

QString MemoriesViewModel::needsDayLabel() const
{
    return QStringLiteral("Needs a day");
}

QString MemoriesViewModel::pickerFallbackLine() const
{
    if (m_access == LibraryAccess::Full)
        return {};
    if (!m_pickerFallbackShown)
        return {};
    return QStringLiteral("Pick photos yourself.");
}

QString MemoriesViewModel::useForNextLabel() const
{
    return QStringLiteral("Use for the next 7 items");
}

QString MemoriesViewModel::connectDriveLabel() const
{
    return QStringLiteral("Connect Google Drive");
}

QString MemoriesViewModel::notNowLabel() const
{
    return QStringLiteral("Not now");
}

QString MemoriesViewModel::noOffPhoneCopyLine() const
{
    // Product-spec 14.6, at rest and after a decline: until this traveler's
    // own Drive is connected there is no off-phone copy. The screen paints it
    // only while that is true, so the sentence never outlives its truth.
    return QStringLiteral("No copy off this phone yet");
}

bool MemoriesViewModel::driveConnected() const
{
    return m_drive && !m_scopeName.isEmpty() && m_drive->hasTarget(m_scopeName);
}

QString MemoriesViewModel::driveSpaceLine() const
{
    // The space report is a fact a traveler reads, never a gate (app-spec
    // 3.5). The line paints whatever the numbers are - a shortfall included -
    // and nothing about taking a photo or a video reads it first. Unknown
    // free space is reported as what it is: what is still to send, and no
    // number on the other side.
    if (!driveConnected())
        return {};
    const DriveSpaceReport report = m_drive->spaceReport(m_scopeName);
    const QString needed = QLocale().formattedDataSize(
        report.neededBytes, 1, QLocale::DataSizeSIFormat);
    if (report.freeBytes < 0)
        return QStringLiteral("%1 to back up").arg(needed);
    return QStringLiteral("%1 to back up \u00B7 %2 free")
        .arg(needed,
             QLocale().formattedDataSize(report.freeBytes, 1,
                                         QLocale::DataSizeSIFormat));
}

void MemoriesViewModel::setDriveBackup(DriveBackupController *backup)
{
    if (m_drive == backup)
        return;
    m_drive = backup;
    if (backup) {
        // The controller's own signal forwards as this ViewModel's driveChanged:
        // a pass, a consent, or a revoked grant all repaint the offer.
        connect(backup, &DriveBackupController::backupChanged,
                this, &MemoriesViewModel::driveChanged);
    }
    emit driveChanged();
}

void MemoriesViewModel::setDriveSignIn(DriveSignIn *signIn)
{
    m_driveSignIn = signIn;
}

void MemoriesViewModel::connectDrive()
{
    if (!m_driveSignIn || m_scopeName.isEmpty())
        return;
    const QString scopeId = m_scopeName;
    QPointer<MemoriesViewModel> guard(this);
    m_driveSignIn->startSignIn(scopeId,
                               [guard, scopeId](const QString &accountId,
                                                const QString &folderId,
                                                bool ok) {
        // The completion carries no token and the plan's connect is no longer
        // called here: consent is the wire's to have completed, and the one
        // thing this lambda does is hand the plan the finished consent.
        if (guard && guard->m_drive)
            guard->m_drive->completeConsent(scopeId, accountId, folderId, ok);
        if (guard)
            emit guard->driveChanged();
    });
}

void MemoriesViewModel::notNow()
{
    if (!m_drive || m_scopeName.isEmpty())
        return;
    m_drive->decline(m_scopeName);
    emit driveChanged();
}

void MemoriesViewModel::refresh()
{
    if (m_index) {
        m_index->repairSidewaysLandscapes();
        if (m_location) {
            const std::optional<CaptureCoords> fix = m_location->coords();
            if (fix.has_value())
                m_index->fillEmptyPlaces(fix->lat, fix->lon, m_location->placeName());
        }
        m_index->purgeExpired();
    }
    if (m_capture)
        setOffers(m_capture->rankedOffers());
    rebuild();
}

bool MemoriesViewModel::selectNeighbor(int delta)
{
    if (delta == 0)
        return false;
    const int step = delta > 0 ? 1 : -1;
    QStringList ids;
    for (const MemoryRowView &row : m_items.rows()) {
        if (!row.isHeader && !row.id.isEmpty())
            ids.append(row.id);
    }
    const int at = ids.indexOf(m_selectedId);
    if (at < 0)
        return false;
    const int next = at + step;
    if (next < 0 || next >= ids.size())
        return false;
    select(ids.at(next));
    return true;
}

QString MemoriesViewModel::neighborSource(int delta) const
{
    if (delta == 0 || !m_index)
        return {};
    const int step = delta > 0 ? 1 : -1;
    QStringList ids;
    for (const MemoryRowView &row : m_items.rows()) {
        if (!row.isHeader && !row.id.isEmpty())
            ids.append(row.id);
    }
    const int at = ids.indexOf(m_selectedId);
    if (at < 0)
        return {};
    const int next = at + step;
    if (next < 0 || next >= ids.size())
        return {};
    // A swipe preview is a photo, never the video file itself. A video's
    // neighbor is its poster, exactly as the still's source chooses the poster
    // for a video - so the incoming image never decodes a video container.
    const CaptureRecord neighbor = m_index->get(ids.at(next));
    if (neighbor.kind == QLatin1String("video"))
        return posterUrlOf(neighbor);
    return fileUrlOf(neighbor);
}

QString MemoriesViewModel::dayHeading(const QString &isoDay) const
{
    const QDate day = QDate::fromString(isoDay, Qt::ISODate);
    if (!day.isValid())
        return isoDay;
    return QLocale(QLocale::English, QLocale::UnitedStates).toString(day, QStringLiteral("dddd, MMMM d"));
}

void MemoriesViewModel::openDay(const QString &dayDate)
{
    if (dayDate.isEmpty())
        return;
    for (const MemoryRowView &row : m_items.rows()) {
        if (row.isHeader || row.id.isEmpty() || row.dayDate != dayDate)
            continue;
        select(row.id);
        return;
    }
}

void MemoriesViewModel::setLocation(LocationSource *location)
{
    m_location = location;
}

void MemoriesViewModel::select(const QString &id)
{
    m_selectedId = id;
    m_confirmOpen = false;
    emit confirmOpenChanged();
    CaptureRecord rec;
    if (m_index)
        rec = m_index->get(id);
    if (rec.id.isEmpty())
        rec.id = id;
    paintSelection(rec);
}

void MemoriesViewModel::clearSelection()
{
    m_selectedId.clear();
    m_confirmOpen = false;
    emit confirmOpenChanged();
    paintSelection({});
}

bool MemoriesViewModel::setSelectedCaption(const QString &text)
{
    if (!m_index || m_selectedId.isEmpty())
        return false;
    if (!m_index->setCaption(m_selectedId, text))
        return false;
    paintSelection(m_index->get(m_selectedId));
    return true;
}

void MemoriesViewModel::confirmTrashSelected()
{
    if (!m_index || m_selectedId.isEmpty())
        return;
    if (m_index->isProtected(m_selectedId))
        return;
    m_index->confirmTrash(m_selectedId);
    m_confirmOpen = false;
    emit confirmOpenChanged();
    clearSelection();
    rebuild();
}

void MemoriesViewModel::restoreSelected()
{
    if (!m_index || m_selectedId.isEmpty())
        return;
    m_index->restore(m_selectedId);
    rebuild();
    paintSelection(m_index->get(m_selectedId));
}

void MemoriesViewModel::openTrash()
{
    m_trashOpen = true;
    emit trashOpenChanged();
    clearSelection();
}

void MemoriesViewModel::closeTrash()
{
    m_trashOpen = false;
    emit trashOpenChanged();
    clearSelection();
}

void MemoriesViewModel::openConfirm()
{
    m_confirmOpen = true;
    emit confirmOpenChanged();
}

void MemoriesViewModel::closeConfirm()
{
    m_confirmOpen = false;
    emit confirmOpenChanged();
}

void MemoriesViewModel::setScope(const QString &scopeId)
{
    m_scopeName = scopeId;
    emit scopeChanged();
    // The offer reads the scope: a new traveler is a different target, a
    // different decline, and a different space line.
    emit driveChanged();
    if (!m_findUserId.isEmpty())
        findPerson(m_findUserId);
}

void MemoriesViewModel::enrollPerson(const QString &userId, const QVariantList &photos)
{
    QVector<EnrollmentPhoto> take;
    for (const QVariant &value : photos) {
        EnrollmentPhoto photo;
        const QVariantMap body = value.toMap();
        photo.model = body.value(QStringLiteral("model")).toString();
        const QVariantList embedding = body.value(QStringLiteral("embedding")).toList();
        for (const QVariant &n : embedding)
            photo.embedding.append(n.toFloat());
        take.append(photo);
    }
    enrollPerson(userId, take);
}

void MemoriesViewModel::enrollPerson(const QString &userId,
                                       const QVector<EnrollmentPhoto> &photos)
{
    if (!m_faces || userId.isEmpty() || photos.isEmpty())
        return;
    QVector<EnrollmentPhoto> take = photos;
    if (take.size() > 5)
        take.resize(5);
    if (FaceSignature::compute(take).vectorCount() <= 0)
        return;
    m_faces->addGallery(userId, take.first().embedding);
}

void MemoriesViewModel::confirmMatch(const QString &faceId, const QString &userId)
{
    if (!m_faces || faceId.isEmpty() || userId.isEmpty())
        return;
    m_faces->addMatch(faceId, userId);
    for (const FaceRow &face : m_faces->faces()) {
        if (face.id == faceId && !face.embedding.isEmpty()) {
            m_faces->addGallery(userId, face.embedding);
            break;
        }
    }
}

void MemoriesViewModel::findPerson(const QString &userId)
{
    m_findUserId = userId;
    QVector<MemoryRowView> rows;
    if (m_faces && m_index && !userId.isEmpty()) {
        QSet<QString> captureIds;
        for (const FaceMatchRow &match : m_faces->matches()) {
            if (match.userId != userId)
                continue;
            for (const FaceRow &face : m_faces->faces()) {
                if (face.id == match.faceId)
                    captureIds.insert(face.captureId);
            }
        }
        for (const CaptureRecord &rec : m_index->listVisible()) {
            if (!captureIds.contains(rec.id))
                continue;
            MemoryRowView row;
            row.id = rec.id;
            row.kind = rec.kind;
            row.source = rec.source;
            row.poster = posterUrlOf(rec);
            row.caption = rec.caption;
            row.dayDate = rec.dayDate;
            row.kindLabel = kindLabelOf(rec.kind);
            row.durationLine = durationLineOf(rec.durationMs, rec.kind);
            rows.append(row);
        }
    }
    m_matches.setRows(rows);
    emit matchesChanged();
}

void MemoriesViewModel::clearFind()
{
    m_findUserId.clear();
    m_matches.setRows({});
    emit matchesChanged();
}

void MemoriesViewModel::openTray()
{
    if (m_searchOpen) {
        m_searchOpen = false;
        emit searchOpenChanged();
    }
    m_trayOpen = true;
    m_pickerFallbackShown = true;
    emit trayOpenChanged();
    emit trayChanged();
}

void MemoriesViewModel::closeTray()
{
    if (!m_trayOpen)
        return;
    m_trayOpen = false;
    emit trayOpenChanged();
}

void MemoriesViewModel::openSearch()
{
    if (m_trayOpen)
        closeTray();
    m_searchOpen = true;
    emit searchOpenChanged();
}

void MemoriesViewModel::closeSearch()
{
    if (!m_searchOpen)
        return;
    m_searchOpen = false;
    emit searchOpenChanged();
}

void MemoriesViewModel::dismissBanner()
{
    m_bannerSeenDay = m_today;
    m_bannerSeenCount = pendingCount();
    m_bannerVisible = false;
    emit bannerChanged();
}

void MemoriesViewModel::togglePreselect(const QString &id)
{
    if (m_preselected.contains(id))
        m_preselected.remove(id);
    else
        m_preselected.insert(id);
    rebuildTray();
}

void MemoriesViewModel::expandGroup(const QString &groupId)
{
    m_expandedGroups.insert(groupId);
    rebuildTray();
}

void MemoriesViewModel::approveDay(const QString &dayDate)
{
    if (!m_capture)
        return;
    for (const ScanOffer &offer : m_offers) {
        if (!m_preselected.contains(offer.key))
            continue;
        const QString day = offer.bind.needsDay ? QString() : offer.bind.dayDate;
        if (day != dayDate && !(dayDate.isEmpty() && offer.bind.needsDay))
            continue;
        m_capture->approve(offer.key);
    }
    if (m_capture)
        setOffers(m_capture->rankedOffers());
    rebuild();
}

void MemoriesViewModel::setScreening(const ScreeningService *screening)
{
    if (m_screening == screening)
        return;
    m_screening = screening;
    emit screeningChanged();
}

void MemoriesViewModel::shareDay(const QString &dayDate)
{
    if (!shareDayEnabled() || dayDate.isEmpty())
        return;
    emit shareDayRequested(dayDate);
}

void MemoriesViewModel::chooseDay(const QString &id, const QString &dayDate)
{
    if (id.isEmpty() || !isIsoDay(dayDate))
        return;
    for (ScanOffer &offer : m_offers) {
        if (offer.key != id)
            continue;
        offer.bind.dayDate = dayDate;
        offer.bind.needsDay = false;
        break;
    }
    if (m_useForNextLeft > 0 && m_useForNextDay == dayDate) {
        --m_useForNextLeft;
    }
    rebuildTray();
}

void MemoriesViewModel::useForNext(const QString &id, const QString &dayDate)
{
    if (!isIsoDay(dayDate))
        return;
    m_useForNextDay = dayDate;
    m_useForNextLeft = 7;
    chooseDay(id, dayDate);
    int applied = 1;
    for (ScanOffer &offer : m_offers) {
        if (applied >= 7)
            break;
        if (offer.key == id)
            continue;
        if (!offer.bind.needsDay)
            continue;
        offer.bind.dayDate = dayDate;
        offer.bind.needsDay = false;
        ++applied;
    }
    m_useForNextLeft = 0;
    rebuildTray();
}

void MemoriesViewModel::rebuild()
{
    QVector<CaptureRecord> visible;
    QVector<CaptureRecord> trash;
    if (m_index) {
        visible = m_index->listVisible();
        trash = m_index->listTrash();
    }
    std::sort(visible.begin(), visible.end(), [](const CaptureRecord &a, const CaptureRecord &b) {
        if (a.dayDate != b.dayDate)
            return a.dayDate > b.dayDate;
        if (a.shipAt != b.shipAt)
            return a.shipAt > b.shipAt;
        return a.id > b.id;
    });
    m_capturedCount = visible.size();
    QVector<MemoryRowView> painted;
    QString lastDay;
    for (const CaptureRecord &rec : visible) {
        if (!m_kindFilter.isEmpty() && rec.kind != m_kindFilter)
            continue;
        if (!rec.dayDate.isEmpty() && rec.dayDate != lastDay) {
            MemoryRowView header;
            header.isHeader = true;
            header.dayDate = rec.dayDate;
            painted.append(header);
            lastDay = rec.dayDate;
        }
        MemoryRowView row;
        row.id = rec.id;
        row.kind = rec.kind;
        row.source = rec.source;
        row.poster = posterUrlOf(rec);
        row.fileUrl = fileUrlOf(rec);
        row.transcript = rec.transcript;
        if (rec.kind == QLatin1String("photo"))
            row.poster = fileUrlOf(rec);
        row.caption = rec.caption;
        row.dayDate = rec.dayDate;
        row.shipTime = rec.shipAt;
        row.kindLabel = kindLabelOf(rec.kind);
        row.durationLine = durationLineOf(rec.durationMs, rec.kind);
        row.whenLine = whenStamp(rec.wallAt.isEmpty() ? rec.shipAt : rec.wallAt,
                                 QStringLiteral("h:mm AP"));
        row.placeLine = whereLine(rec);
        if (row.caption.isEmpty())
            row.caption = row.kindLabel;
        painted.append(row);
    }
    m_items.setRows(painted);

    QVector<MemoryRowView> trashRows;
    for (const CaptureRecord &rec : trash) {
        MemoryRowView row;
        row.id = rec.id;
        row.kind = rec.kind;
        row.isTrash = true;
        row.kindLabel = kindLabelOf(rec.kind);
        row.caption = rec.caption;
        if (row.caption.isEmpty())
            row.caption = row.kindLabel;
        row.dayDate = rec.dayDate;
        row.trashLeaveLine = leaveLineOf(rec.trashAfter);
        trashRows.append(row);
    }
    m_trash.setRows(trashRows);
    emit itemsChanged();
    emit trashChanged();
    // A capture that lands changes what is still to send, so the space line
    // re-answers with the rows the index now holds.
    emit driveChanged();
    if (trashCount() == 0 && m_trashOpen) {
        m_trashOpen = false;
        emit trashOpenChanged();
    }
}

void MemoriesViewModel::rebuildTray()
{
    // Step 8 (v2 finding 10): the tray is flat - one row per offer, no day
    // headers. Each row paints the picture, a US weekday, and Back, and
    // nothing else: no confidence word, no reason line, no day chips, no
    // use-for-next, no share gate.
    QVector<MemoryRowView> rows;
    QVector<ScanOffer> dated;
    QVector<ScanOffer> needs;
    for (const ScanOffer &offer : m_offers) {
        if (offer.bind.needsDay)
            needs.append(offer);
        else
            dated.append(offer);
    }
    std::sort(dated.begin(), dated.end(), [](const ScanOffer &a, const ScanOffer &b) {
        return a.bind.dayDate > b.bind.dayDate;
    });
    auto appendOffer = [&](const ScanOffer &offer, bool needsDay) {
        const QString groupId = offer.group.ids.size() > 1 ? offer.group.ids.join(QLatin1Char(','))
                                                          : QString();
        const bool expanded = groupId.isEmpty() || m_expandedGroups.contains(groupId);
        const bool suggested = offer.group.suggestedId == offer.key
            || offer.suggestion.suggestedId == offer.key
            || offer.group.ids.size() <= 1;
        if (!expanded && !suggested)
            return;
        MemoryRowView row;
        row.id = offer.key;
        row.kind = offer.item.kind;
        row.dayDate = offer.bind.dayDate;
        row.preselected = m_preselected.contains(offer.key);
        row.groupId = groupId;
        row.groupExtraCount = offer.group.ids.size() > 1 ? offer.group.ids.size() - 1 : 0;
        if (row.groupExtraCount > 0)
            row.groupExtraLine = QLatin1Char('+') + QString::number(row.groupExtraCount);
        row.needsDay = needsDay;
        row.confidenceWord = offer.shortlist.confidenceWord;
        row.reasonLine = offer.shortlist.reasonLine;
        row.plainDays = offer.shortlist.plainDays;
        if (offer.shortlist.confidenceWord == QLatin1String("Cannot tell"))
            row.confidenceWord = QStringLiteral("Cannot tell");
        else {
            for (const ShortlistChip &chip : offer.shortlist.chips)
                row.dayChips.append(chip.dayDate);
        }
        // The picture is the scan's chip replica (D-19): a 64 px JPEG kept for
        // exactly this kind of chip painting, never a detector input. Carried
        // as a data URL so the row needs no file on this app's disk.
        if (!offer.item.thumbnail.isEmpty()) {
            row.source = QStringLiteral("data:image/jpeg;base64,")
                + QString::fromLatin1(offer.item.thumbnail.toBase64());
        }
        rows.append(row);
    };
    for (const ScanOffer &offer : dated)
        appendOffer(offer, false);
    for (const ScanOffer &offer : needs)
        appendOffer(offer, true);
    m_tray.setRows(rows);
    if (pendingCount() <= 0)
        m_bannerVisible = false;
    else if (!m_bannerVisible)
        m_bannerVisible = m_banner.shouldShow(m_today, pendingCount(), m_bannerSeenDay,
                                               m_bannerSeenCount);
    emit trayChanged();
    emit bannerChanged();
}

void MemoriesViewModel::paintSelection(const CaptureRecord &row)
{
    m_selectedCaption = row.caption;
    m_selectedKind = kindLabelOf(row.kind);
    m_selectedSource = fileUrlOf(row);
    m_selectedPoster = posterUrlOf(row);
    m_selectedTranscript = row.transcript;
    m_selectedDay = row.dayDate;
    m_selectedWhen = whenStamp(row.wallAt.isEmpty() ? row.shipAt : row.wallAt,
                               QStringLiteral("dddd, MMMM d, yyyy, h:mm AP"));
    m_selectedWhere = whereLine(row);
    m_durationLine = durationLineOf(row.durationMs, row.kind);
    m_trashLeaveLine = leaveLineOf(row.trashAfter);
    m_confidenceWord.clear();
    m_reasonLine.clear();
    m_dayChips.clear();
    m_groupExtraCount = 0;
    for (const MemoryRowView &trayRow : m_tray.rows()) {
        if (trayRow.id == row.id) {
            m_confidenceWord = trayRow.confidenceWord;
            m_reasonLine = trayRow.reasonLine;
            m_dayChips = trayRow.dayChips;
            m_groupExtraCount = trayRow.groupExtraCount;
            break;
        }
    }
    emit selectionChanged();
}

QString MemoriesViewModel::kindLabelOf(const QString &kind) const
{
    if (kind == QLatin1String("video"))
        return videoLabel();
    if (kind == QLatin1String("voice"))
        return voiceLabel();
    if (kind == QLatin1String("note"))
        return noteLabel();
    if (kind == QLatin1String("photo"))
        return photoLabel();
    return {};
}

QString MemoriesViewModel::durationLineOf(int durationMs, const QString &kind) const
{
    if (durationMs <= 0)
        return kindLabelOf(kind);
    const int secs = durationMs / 1000;
    const int mins = secs / 60;
    const int rem = secs % 60;
    if (mins <= 0)
        return QString::number(secs) + QLatin1Char('s');
    return QString::number(mins) + QLatin1Char('m')
        + QString::number(rem).rightJustified(2, QLatin1Char('0'));
}

QString whenStamp(const QString &iso, const QString &pattern)
{
    const QDateTime at = QDateTime::fromString(iso, Qt::ISODate);
    if (!at.isValid())
        return {};
    return QLocale(QLocale::English, QLocale::UnitedStates).toString(at.toLocalTime(), pattern);
}

QString MemoriesViewModel::whereLine(const CaptureRecord &rec) const
{
    // A place name wins. Otherwise the port day the picture is filed under.
    // Only when neither exists do we say the place is unknown - never coords.
    const QString place = rec.placeName.trimmed();
    if (!place.isEmpty())
        return place;
    const QDate day = QDate::fromString(rec.dayDate, Qt::ISODate);
    if (day.isValid())
        return dayHeading(rec.dayDate);
    return placeUnknownLine();
}

QString MemoriesViewModel::fileUrlOf(const CaptureRecord &row) const
{
    const QString root = m_index ? m_index->mediaRoot() : QString();
    if (root.isEmpty() || row.path.isEmpty())
        return {};
    return safeFileUrl(QUrl::fromLocalFile(QDir(root).filePath(row.path)).toString());
}

QString MemoriesViewModel::posterUrlOf(const CaptureRecord &row) const
{
    const QString root = m_index ? m_index->mediaRoot() : QString();
    if (root.isEmpty() || row.poster.isEmpty())
        return {};
    return safeFileUrl(QUrl::fromLocalFile(QDir(root).filePath(row.poster)).toString());
}

QString MemoriesViewModel::leaveLineOf(const QString &trashAfter) const
{
    if (trashAfter.isEmpty())
        return {};
    const QDateTime at = QDateTime::fromString(trashAfter, Qt::ISODate);
    if (!at.isValid())
        return {};
    // Step 6: the deletion day uses the same US weekday form as the photo's day
    // header and says the picture is removed that day.
    return QStringLiteral("Removed ")
        + QLocale(QLocale::English, QLocale::UnitedStates).toString(at.date(), QStringLiteral("dddd, MMMM d"));
}

QString MemoriesViewModel::safeFileUrl(const QString &url) const
{
    if (url.isEmpty())
        return {};
    if (!url.startsWith(QLatin1String("file:")))
        return {};
    return url;
}
