#include "TodayViewModel.h"

#include "OccasionFilterService.h"
#include "AppConfig.h"
#include "AppMode.h"
#include "ShipClockHorizonService.h"
#include "StartupClock.h"
#include "QmlSingleton.h"
#include "SessionInstall.h"

#include "SemanticPalette.h"
#include "capture/CaptureClock.h"
#include "capture/CaptureController.h"
#include "capture/DayBinder.h"
#include "AshoreWindow.h"
#include "DayEventStore.h"
#include "FixtureRepository.h"
#include "HeroResolve.h"
#include "HeroSourceResolver.h"
#include "ITripRepository.h"
#include "SkinController.h"
#include "SkinSurface.h"
#include "ui/Formats.h"
#include "TripGateViewModel.h"
#include "ChannelState.h"
#include "RecordId.h"
#include "SyncChip.h"

#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QUrl>

namespace {

// The journal separator, written as a code point so this file stays ASCII and
// no compiler codepage guess can change what is painted. The two sync glyphs
// that used to sit beside it moved to SyncChip.cpp (Brief 13 C4) - one body for
// both screens, so a second screen cannot grow a second glyph table.
const QChar kMiddleDot(0x00B7);

struct RichEventMeta {
    QString note;
    QString endHhmm;
    QString dressCode;
    QString exposure;
    QString activityLevel;
    QString cost;
    QString bookingRef;
    bool cashRequired{false};
};

QString composeRichDetail(const RichEventMeta &m)
{
    QStringList lines;
    if (!m.note.trimmed().isEmpty())
        lines.append(m.note.trimmed());
    QStringList meta;
    if (!m.endHhmm.trimmed().isEmpty())
        meta.append(QStringLiteral("End: ") + m.endHhmm.trimmed());
    if (!m.dressCode.trimmed().isEmpty())
        meta.append(QStringLiteral("Dress: ") + m.dressCode.trimmed());
    if (!m.exposure.trimmed().isEmpty())
        meta.append(QStringLiteral("Exposure: ") + m.exposure.trimmed());
    if (!m.activityLevel.trimmed().isEmpty())
        meta.append(QStringLiteral("Activity: ") + m.activityLevel.trimmed());
    if (!m.cost.trimmed().isEmpty())
        meta.append(QStringLiteral("Cost: ") + m.cost.trimmed());
    if (!m.bookingRef.trimmed().isEmpty())
        meta.append(QStringLiteral("Ref: ") + m.bookingRef.trimmed());
    if (m.cashRequired)
        meta.append(QStringLiteral("Cash required"));
    if (!meta.isEmpty())
        lines.append(meta.join(QStringLiteral(" ") + kMiddleDot + QStringLiteral(" ")));
    return lines.join(QLatin1Char('\n'));
}

RichEventMeta parseRichDetail(const QString &detail, const QString &fallbackNote)
{
    RichEventMeta out;
    out.note = fallbackNote.trimmed();
    if (detail.trimmed().isEmpty())
        return out;
    const QString sep = QStringLiteral(" ") + kMiddleDot + QStringLiteral(" ");
    const QStringList lines = detail.split(QLatin1Char('\n'));
    QStringList noteLines;
    for (const QString &line : lines) {
        const QStringList tokens = line.split(sep);
        bool anyStructured = false;
        for (const QString &tok : tokens) {
            const QString t = tok.trimmed();
            if (t.startsWith(QStringLiteral("End: ")) || t.startsWith(QStringLiteral("Dress: "))
                || t.startsWith(QStringLiteral("Exposure: "))
                || t.startsWith(QStringLiteral("Activity: "))
                || t.startsWith(QStringLiteral("Cost: "))
                || t.startsWith(QStringLiteral("Ref: "))
                || t == QLatin1String("Cash required")) {
                anyStructured = true;
            }
        }
        if (!anyStructured) {
            noteLines.append(line);
            continue;
        }
        for (const QString &tok : tokens) {
            const QString t = tok.trimmed();
            if (t.startsWith(QStringLiteral("End: ")))
                out.endHhmm = t.mid(5).trimmed();
            else if (t.startsWith(QStringLiteral("Dress: ")))
                out.dressCode = t.mid(7).trimmed();
            else if (t.startsWith(QStringLiteral("Exposure: ")))
                out.exposure = t.mid(10).trimmed();
            else if (t.startsWith(QStringLiteral("Activity: ")))
                out.activityLevel = t.mid(10).trimmed();
            else if (t.startsWith(QStringLiteral("Cost: ")))
                out.cost = t.mid(6).trimmed();
            else if (t.startsWith(QStringLiteral("Ref: ")))
                out.bookingRef = t.mid(5).trimmed();
            else if (t == QLatin1String("Cash required"))
                out.cashRequired = true;
        }
    }
    const QString joinedNotes = noteLines.join(QLatin1Char('\n')).trimmed();
    if (!joinedNotes.isEmpty() || fallbackNote.trimmed().isEmpty())
        out.note = joinedNotes;
    return out;
}

} // namespace

OccasionModel::OccasionModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void OccasionModel::setRows(const QVector<Occasion> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

void OccasionModel::refreshColors()
{
    if (m_rows.isEmpty())
        return;
    const QList<int> roles{TimeColorRole, NameColorRole, MeridiemColorRole};
    emit dataChanged(index(0, 0), index(m_rows.size() - 1, 0), roles);
}

const Occasion *OccasionModel::at(int row) const
{
    if (row < 0 || row >= m_rows.size())
        return nullptr;
    return &m_rows.at(row);
}

int OccasionModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant OccasionModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.model() != this)
        return QVariant();
    const Occasion *occasion = at(index.row());
    if (!occasion)
        return QVariant();
    const SkinTokens &tokens = skinSurface()->tokens();
    switch (role) {
    case TimeRole:
        return occasion->time;
    case ClockRole:
        return occasion->clock;
    case MeridiemRole:
        return occasion->meridiem;
    case NameRole:
        return occasion->name;
    case NoteRole:
        return occasion->note;
    case EyebrowRole:
        return occasion->eyebrow;
    case DetailRole:
        return occasion->detail;
    case CriticalRole:
        return occasion->critical;
    case TimeColorRole:
        return SemanticPalette::colorFor(
            tokens, occasion->critical ? QStringLiteral("diaryCritical")
                                       : QStringLiteral("diaryOrdinary"));
    case NameColorRole:
        return SemanticPalette::colorFor(
            tokens, occasion->critical ? QStringLiteral("diaryCriticalName")
                                       : QStringLiteral("diaryOrdinaryName"));
    case MeridiemColorRole:
        return SemanticPalette::colorFor(
            tokens, occasion->critical ? QStringLiteral("diaryCriticalMeridiem")
                                       : QStringLiteral("diaryOrdinaryMeridiem"));
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> OccasionModel::roleNames() const
{
    return {
        {TimeRole, "time"},
        {ClockRole, "clock"},
        {MeridiemRole, "meridiem"},
        {NameRole, "name"},
        {NoteRole, "note"},
        {EyebrowRole, "eyebrow"},
        {DetailRole, "detail"},
        {CriticalRole, "critical"},
        {TimeColorRole, "timeColor"},
        {NameColorRole, "nameColor"},
        {MeridiemColorRole, "meridiemColor"},
    };
}

TodayViewModel::TodayViewModel(QObject *parent)
    : QObject(parent)
    , m_artwork(this)
    , m_diary(this)
    , m_occasions(this)
{
    m_artwork.setPaintedHero([this] { return heroSource(); });
    connect(&m_artwork, &DayArtworkCoordinator::journalChanged,
            this, &TodayViewModel::journalChanged);
    connect(&m_artwork, &DayArtworkCoordinator::artworkStateChanged,
            this, &TodayViewModel::artworkStateChanged);
    connect(&m_artwork, &DayArtworkCoordinator::detailChanged,
            this, &TodayViewModel::detailChanged);
    connect(&m_diary, &DiaryVM::eventsChanged, this, &TodayViewModel::paintDiary);
    connect(skinSurface(), &SkinController::skinChanged,
            &m_occasions, &OccasionModel::refreshColors);
    connect(skinSurface(), &SkinController::skinChanged,
            this, &TodayViewModel::skinChipChanged);
    connect(CaptureController::instance(), &CaptureController::recentChanged,
            this, &TodayViewModel::journalChanged);
    if (TripGateViewModel *gate = TripGateViewModel::instance()) {
        connect(gate, &TripGateViewModel::activeTripChanged, this, [this]() {
            notifyAll();
        });
    }
}

TodayViewModel *TodayViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    StartupClock::instance().mark(QStringLiteral("today_create"));
    auto *viewModel = qmlFreshInstance<TodayViewModel>(engine);
    auto *repo = FixtureRepository::instance();
    StartupClock::instance().mark(QStringLiteral("fixture_ready"));
    viewModel->setTripRepository(repo);
    StartupClock::instance().mark(QStringLiteral("repo_bound"));
    viewModel->setDayEventStore(DayEventStore::defaultStore());
    SessionInstall::fire(viewModel);
    StartupClock::instance().mark(QStringLiteral("today_created"));
    return viewModel;
}

void TodayViewModel::setTripRepository(ITripRepository *repo)
{
    if (m_repo != repo) {
        if (m_repo)
            QObject::disconnect(&m_repo->notifier(), nullptr, this, nullptr);
        m_repo = repo;
        m_active.setRepository(repo);
        m_artwork.setRepository(repo);
        if (m_repo)
            QObject::connect(&m_repo->notifier(), &TripRepositorySignals::changed,
                             this, &TodayViewModel::notifyAll);
    }
    notifyAll();
}

void TodayViewModel::setDayEventStore(DayEventStore *store)
{
    if (m_diary.store() == store)
        return;
    m_diary.setStore(store);
    paintDiary();
}

QString TodayViewModel::addEvent(const QString &startHhmm, const QString &name,
                                 const QString &note)
{
    return saveRichEvent(QString(), startHhmm, QString(), name, note,
                         QString(), QString(), QString(), QString(), QString(), false);
}

QString TodayViewModel::saveRichEvent(const QString &existingId,
                                      const QString &startHhmm,
                                      const QString &endHhmm,
                                      const QString &name,
                                      const QString &note,
                                      const QString &dressCode,
                                      const QString &exposure,
                                      const QString &activityLevel,
                                      const QString &cost,
                                      const QString &bookingRef,
                                      bool cashRequired)
{
    if (!m_diary.store())
        return {};
    const DayRow *day = visibleDayRow();
    if (!day || !day->date.isValid())
        return {};
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty())
        return {};

    RichEventMeta meta;
    meta.note = note.trimmed();
    meta.endHhmm = endHhmm.trimmed();
    meta.dressCode = dressCode.trimmed();
    meta.exposure = exposure.trimmed();
    meta.activityLevel = activityLevel.trimmed();
    meta.cost = cost.trimmed();
    meta.bookingRef = bookingRef.trimmed();
    meta.cashRequired = cashRequired;

    DayEventEntry event;
    event.id = existingId.trimmed().isEmpty() ? newPbRecordId() : existingId.trimmed();
    event.tripId = TripGateViewModel::instance()->activeTripId();
    event.date = day->date;
    event.start = startHhmm.trimmed();
    event.name = trimmed;
    event.note = meta.note;
    event.detail = composeRichDetail(meta);
    if (event.detail.isEmpty())
        event.detail = event.note;
    event.scope = QStringLiteral("Trip"); // TP-16: Scope A only
    event.kind = QStringLiteral("other");
    m_diary.save(event);
    return event.id;
}

void TodayViewModel::removeEvent(const QString &id)
{
    m_diary.remove(id);
}

bool TodayViewModel::deleteSelectedEvent()
{
    const QString id = selectedEventId();
    if (id.isEmpty() || !selectedCanEdit())
        return false;
    m_diary.remove(id);
    setSelectedOccasion(-1);
    return true;
}

QString TodayViewModel::skinChipLabel() const
{
    return skinSurface()->skinName();
}

QStringList TodayViewModel::exposureChoices() const
{
    return {QStringLiteral("indoor"), QStringLiteral("outdoor"), QStringLiteral("mixed")};
}

QStringList TodayViewModel::activityLevelChoices() const
{
    return {QStringLiteral("low"), QStringLiteral("moderate"), QStringLiteral("high")};
}

bool TodayViewModel::selectedCanEdit() const
{
    const QString id = selectedEventId();
    if (id.isEmpty() || !m_diary.store())
        return false;
    for (const DayEventEntry &entry : m_diary.store()->events()) {
        if (entry.id == id)
            return true;
    }
    return false;
}

QString TodayViewModel::selectedEventId() const
{
    const Occasion *occ = m_occasions.at(m_selectedOccasion);
    return occ ? occ->id : QString();
}

QString TodayViewModel::selectedStartHhmm() const
{
    const Occasion *occ = m_occasions.at(m_selectedOccasion);
    if (!occ)
        return {};
    return occ->start.isEmpty() ? occ->clock : occ->start;
}

QString TodayViewModel::selectedEndHhmm() const
{
    const Occasion *occ = m_occasions.at(m_selectedOccasion);
    if (!occ)
        return {};
    const RichEventMeta m = parseRichDetail(occ->detail, occ->note);
    return m.endHhmm.isEmpty() ? occ->end : m.endHhmm;
}

QString TodayViewModel::selectedRawNote() const
{
    const Occasion *occ = m_occasions.at(m_selectedOccasion);
    return occ ? parseRichDetail(occ->detail, occ->note).note : QString();
}

QString TodayViewModel::selectedDressCode() const
{
    const Occasion *occ = m_occasions.at(m_selectedOccasion);
    return occ ? parseRichDetail(occ->detail, occ->note).dressCode : QString();
}

QString TodayViewModel::selectedExposure() const
{
    const Occasion *occ = m_occasions.at(m_selectedOccasion);
    return occ ? parseRichDetail(occ->detail, occ->note).exposure : QString();
}

QString TodayViewModel::selectedActivityLevel() const
{
    const Occasion *occ = m_occasions.at(m_selectedOccasion);
    return occ ? parseRichDetail(occ->detail, occ->note).activityLevel : QString();
}

QString TodayViewModel::selectedCost() const
{
    const Occasion *occ = m_occasions.at(m_selectedOccasion);
    return occ ? parseRichDetail(occ->detail, occ->note).cost : QString();
}

QString TodayViewModel::selectedBookingRef() const
{
    const Occasion *occ = m_occasions.at(m_selectedOccasion);
    return occ ? parseRichDetail(occ->detail, occ->note).bookingRef : QString();
}

bool TodayViewModel::selectedCashRequired() const
{
    const Occasion *occ = m_occasions.at(m_selectedOccasion);
    return occ && parseRichDetail(occ->detail, occ->note).cashRequired;
}

void TodayViewModel::setCaptionChannel(AssetChannel *channel)
{
    m_artwork.setCaptionChannel(channel);
}

void TodayViewModel::setArtworkChannel(AssetChannel *channel)
{
    m_artwork.setArtworkChannel(channel);
}

void TodayViewModel::setPipelineLog(IPipelineLog *log)
{
    m_artwork.setPipelineLog(log);
}

void TodayViewModel::setBaseUrl(const QString &url)
{
    m_artwork.setBaseUrl(url);
}

void TodayViewModel::setCacheFileUrl(const QString &url)
{
    m_artwork.setCacheFileUrl(url);
}

QString TodayViewModel::artworkState() const
{
    return m_artwork.artworkState();
}

void TodayViewModel::setArtworkState(const QString &state)
{
    m_artwork.setArtworkState(state);
}

void TodayViewModel::onPollTimeout()
{
    m_artwork.poll();
}

const DayRow *TodayViewModel::visibleDayRow() const
{
    return m_active.visibleDay();
}

void TodayViewModel::paintDiary()
{
    const DayRow *day = visibleDayRow();
    const QDate paintedDate = day ? day->date : QDate();
    const bool sameDay = paintedDate.isValid() && paintedDate == m_paintedDate;
    QString previousId;
    if (const Occasion *open = m_occasions.at(m_selectedOccasion))
        previousId = open->id;

    const QVector<Occasion> merged = m_diary.paint(
        m_repo ? m_repo->occasions() : QVector<Occasion>{}, paintedDate);

    QList<OccasionRow> choiceRows;
    choiceRows.reserve(merged.size());
    for (const Occasion &row : merged)
        choiceRows.append(row);
    m_categoryChoices = OccasionFilterService::categoryChoices(choiceRows);
    const QString allName = OccasionFilterService::categoryName(OccasionCategory::All);
    const bool known = m_activeCategory == allName
        || m_categoryChoices.contains(m_activeCategory);
    if (!known)
        m_activeCategory = allName;

    QVector<Occasion> painted = merged;
    if (m_activeCategory != allName) {
        painted.clear();
        const QList<OccasionRow> kept = OccasionFilterService::filterOccasions(
            choiceRows, OccasionFilterService::categoryByName(m_activeCategory));
        for (const OccasionRow &row : kept)
            painted.append(row);
    }
    m_occasions.setRows(painted);
    m_paintedDate = paintedDate;

    int selection = -1;
    if (sameDay && !previousId.isEmpty()) {
        for (int row = 0; row < m_occasions.rowCount(); ++row) {
            const Occasion *candidate = m_occasions.at(row);
            if (candidate && candidate->id == previousId) {
                selection = row;
                break;
            }
        }
    }
    const bool selectionChanged = m_selectedOccasion != selection;
    m_selectedOccasion = selection;

    emit occasionsChanged();
    if (selectionChanged)
        emit selectedOccasionChanged();
    emit detailChanged();
    emit categoriesChanged();
    // A sheet that survived the repaint still wants its plate, and nothing else
    // will ask for it until the next tap.
    m_artwork.ensureSelectedOccasion(m_occasions.at(m_selectedOccasion));
}

// K25: every step here is projection. No step performs I/O, no step asks the
// repository to refresh, and no flag guards re-entry.
void TodayViewModel::notifyAll()
{
    paintDiary();
    m_artwork.ensurePostcard();
    m_artwork.ensureCaption();
    const DayRow *day = visibleDayRow();
    DayIdentityRow ident;
    if (day) {
        ident.id = day->id;
        ident.date = day->date;
        ident.portName = day->portName;
        ident.segmentTimeOffsetMin = day->segmentTimeOffsetMin;
    }
    CaptureController::instance()->setDayStamp(dayStampFrom(day ? &ident : nullptr));
    CaptureController::instance()->setTripWindow(
        m_repo ? tripWindowFrom(m_repo->days()) : TripWindow{});
    emit fixtureChanged();
    emit dateLabelChanged();
    emit journalChanged();
    emit syncChanged();
}

QString TodayViewModel::dateLabel() const
{
    const DayRow *day = visibleDayRow();
    if (!day || !day->date.isValid())
        return QString();
    // Voyage date, not the system clock. QLocale::c so banners do not follow the machine.
    return QLocale::c().toString(day->date, QStringLiteral("dddd, MMMM d"));
}

QString TodayViewModel::currentDateIso() const
{
    const DayRow *day = visibleDayRow();
    if (!day || !day->date.isValid())
        return QString();
    return day->date.toString(Qt::ISODate);
}

QString TodayViewModel::fixtureBanner() const
{
    if (!m_repo || m_repo->source() != Source::Fixture)
        return QString(); // K10: an empty banner claims the day is not the fixture
    return m_repo->snapshot().visible.label;
}

QString TodayViewModel::syncChip() const
{
    if (!m_repo)
        return QString();
    // Brief 13 C4. The composition is SyncChip's, so Leave-by paints the same
    // strip from the same repository state without a second copy of the rule.
    return SyncChip::compose(m_repo->state(), m_repo->occasionState(),
                             m_repo->pending().size());
}

TodayViewModel::SyncFault TodayViewModel::syncFault() const
{
    if (!m_repo)
        return NoSyncFault;
    switch (ChannelState::faultFor(m_repo->state(), m_repo->occasionState())) {
    case ChannelState::FailedSyncFault:
        return FailedSyncFault;
    case ChannelState::OfflineSyncFault:
        return OfflineSyncFault;
    case ChannelState::NoSyncFault:
        break;
    }
    return NoSyncFault;
}

QString TodayViewModel::journalLine() const
{
    const DayRow *day = visibleDayRow();
    if (!day)
        return QString();
    const QString ship = day->vehicleName.trimmed();
    const int dayCount = day->dayCount > 0 ? day->dayCount : m_repo->snapshot().visible.dayCount;
    if (ship.isEmpty()) {
        return QStringLiteral("Day %1 of %2")
            .arg(day->dayNumber)
            .arg(dayCount);
    }
    return QStringLiteral("%1 %2 day %3 of %4")
        .arg(ship)
        .arg(kMiddleDot)
        .arg(day->dayNumber)
        .arg(dayCount);
}

QString TodayViewModel::stampPlace() const
{
    const DayRow *day = visibleDayRow();
    return day ? day->portName.toUpper() : QString();
}

QString TodayViewModel::stampRegion() const
{
    const DayRow *day = visibleDayRow();
    return day ? day->country.trimmed().toUpper() : QString();
}

QString TodayViewModel::stampDate() const
{
    const DayRow *day = visibleDayRow();
    if (!day || !day->date.isValid())
        return QString();
    return QLocale::c().toString(day->date, QStringLiteral("dd MMM yyyy")).toUpper();
}

QString TodayViewModel::postcardCaption() const
{
    if (m_artwork.hasCaptionChannel()) {
        const QString live = m_artwork.cachedCaption();
        if (!live.isEmpty())
            return live;
    }
    if (!m_repo)
        return QString();
    const TripData &trip = m_repo->snapshot().visible;
    const CaptionEntry entry = m_repo->snapshot().captions.value(
        trip.date.toString(QStringLiteral("yyyy-MM-dd")));
    if (!entry.text.isEmpty())
        return entry.text;
    return trip.postcardNote;
}

QString TodayViewModel::visiblePortName() const
{
    const DayRow *day = visibleDayRow();
    return day ? day->portName : QString();
}

QString TodayViewModel::heroSource() const
{
    if (!m_repo)
        return QString();
    // app-spec 2.8 / 6.1: prefer the traveler's own captured photograph from
    // that date when one exists on disk (except under look-lock).
    if (!AppMode::lookLock()) {
        const DayRow *day = visibleDayRow();
        if (day && day->date.isValid()) {
            const CaptureIndex *idx = CaptureController::instance()->index();
            if (idx && !idx->mediaRoot().isEmpty()) {
                const QString wantedIso = day->date.toString(Qt::ISODate);
                const QVector<CaptureRecord> rows = idx->listVisible();
                for (int i = rows.size() - 1; i >= 0; --i) {
                    const CaptureRecord &row = rows.at(i);
                    if (row.kind != QLatin1String("photo") || row.dayDate != wantedIso
                        || row.path.isEmpty()) {
                        continue;
                    }
                    const QString abs = QDir(idx->mediaRoot()).filePath(row.path);
                    if (QFileInfo::exists(abs))
                        return QUrl::fromLocalFile(abs).toString();
                }
            }
        }
    }
    const TripData &trip = m_repo->snapshot().visible;
    const QString visiblePort = visiblePortName();
    QString cached;
    if (m_artwork.hasArtworkChannel() && m_artwork.channelPortName() == visiblePort)
        cached = HeroSourceResolver::usableCacheFileUrl(m_artwork.channelCachedFileUrl());
    if (cached.isEmpty() && m_artwork.visibleHeroPort() == visiblePort)
        cached = HeroSourceResolver::usableCacheFileUrl(m_artwork.visibleHeroUrl());
    if (cached.isEmpty())
        cached = HeroSourceResolver::usableCacheFileUrl(m_artwork.cacheFileUrl());
    if (!cached.isEmpty())
        return cached;
    // Live channel: missing approved file is empty, never a bundled postcard.
    if (!m_artwork.effectiveBaseUrl().isEmpty())
        return QString();
    const QString rel = resolveHero(trip, m_repo->snapshot().artwork).relativePath;
    if (rel.isEmpty())
        return QString();
    return QStringLiteral("qrc:/qt/qml/TripPlanner/assets/") + rel;
}

QString TodayViewModel::ashoreRange() const
{
    if (!m_repo)
        return QString();
    // Brief 12 K7. The repository already chose the source (Brief 10 K5), so
    // this getter branches on that one answer and does no I/O, no wait, and no
    // parse. On a live or last-good day the sentence is composed from the
    // domain row; the fixture's authored string is a design document and must
    // not stand in for a day the server answered for.
    if (m_repo->source() != Source::Fixture) {
        const DayRow *day = m_repo->visibleDay();
        return day ? AshoreWindow::format(day->gangwayOpenMin, day->allAboardMin)
                   : QString();
    }
    return m_repo->snapshot().visible.ashoreRange;
}

bool TodayViewModel::hasAshoreRange() const
{
    return !ashoreRange().isEmpty();
}

// Brief 23 K4. The same land-day rule the Ports list filters by: a valid date
// on a named port call of kind port, embark, or disembark. A sea day - and a
// day with no row at all - is not a land day.
bool TodayViewModel::isLandDay() const
{
    const DayRow *day = visibleDayRow();
    return day && Formats::isLandDay(*day);
}

QString TodayViewModel::portName() const
{
    return visiblePortName();
}

QString TodayViewModel::clockChangeAdvisory() const
{
    if (!m_repo)
        return {};
    const ClockChangeAdvisory adv = ShipClockHorizonService::checkTonight(*m_repo);
    if (adv.deltaMinutes == 0 || AppMode::lookLock())
        return {};
    return adv.message;
}

QString TodayViewModel::activeCategory() const
{
    if (!m_activeCategory.isEmpty())
        return m_activeCategory;
    return OccasionFilterService::categoryName(OccasionCategory::All);
}

void TodayViewModel::setActiveCategory(const QString &category)
{
    if (category == m_activeCategory)
        return;
    m_activeCategory = category;
    paintDiary();
}

bool TodayViewModel::lookLock() const
{
    return AppMode::lookLock();
}

QAbstractItemModel *TodayViewModel::occasions() const
{
    return const_cast<OccasionModel *>(&m_occasions);
}

void TodayViewModel::setSelectedOccasion(int index)
{
    if (m_selectedOccasion == index)
        return;
    m_selectedOccasion = index;
    emit selectedOccasionChanged();
    emit detailChanged();
    m_artwork.ensureSelectedOccasion(m_occasions.at(m_selectedOccasion));
}

QString TodayViewModel::detailTime() const
{
    const Occasion *occasion = m_occasions.at(m_selectedOccasion);
    return occasion ? occasion->time : QString();
}

QString TodayViewModel::detailName() const
{
    const Occasion *occasion = m_occasions.at(m_selectedOccasion);
    return occasion ? occasion->name : QString();
}

QString TodayViewModel::detailBody() const
{
    const Occasion *occasion = m_occasions.at(m_selectedOccasion);
    if (!occasion)
        return QString();
    return occasion->detail.isEmpty() ? occasion->note : occasion->detail;
}

QString TodayViewModel::detailHeroSource() const
{
    const Occasion *occasion = m_occasions.at(m_selectedOccasion);
    if (!occasion)
        return QString();

    const DayRow *day = visibleDayRow();
    const QDate date = day ? day->date : QDate();
    const QString cached = m_artwork.resolvedOccasionUrl(*occasion, date);
    if (!cached.isEmpty())
        return cached;
    // Live channel: a missing approved file is empty, never a bundled plate.
    // Same rule as heroSource(). JournalPhoto paints its own flat plate on an
    // empty url, so an empty answer leaves no hole under the tape.
    if (!m_artwork.effectiveBaseUrl().isEmpty())
        return QString();
    if (m_repo && !occasion->artworkKey.isEmpty()) {
        const ArtworkEntry entry = m_repo->snapshot().artwork.value(occasion->artworkKey);
        if (!entry.file.isEmpty())
            return QStringLiteral("qrc:/qt/qml/TripPlanner/assets/artwork/") + entry.file;
    }
    return QStringLiteral("qrc:/qt/qml/TripPlanner/assets/placeholders/plate_port.webp");
}

QString TodayViewModel::closeLabel() const
{
    return QStringLiteral("Close");
}

void TodayViewModel::selectPrevDay()
{
    m_active.selectPrevDay();
}

void TodayViewModel::selectNextDay()
{
    m_active.selectNextDay();
}

void TodayViewModel::selectLiveDay()
{
    m_active.selectLiveDay();
}

void TodayViewModel::selectDate(const QDate &date)
{
    m_active.selectDate(date);
    notifyAll();
}

void TodayViewModel::restoreLastDate()
{
    if (m_active.restoreLastDate())
        notifyAll();
}

bool TodayViewModel::canGoPrev() const
{
    return m_active.canGoPrev();
}

bool TodayViewModel::canGoNext() const
{
    return m_active.canGoNext();
}

bool TodayViewModel::isLiveDay() const
{
    return m_active.isLiveDay();
}
