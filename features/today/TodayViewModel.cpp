#include "TodayViewModel.h"

#include "AppConfig.h"
#include "StartupClock.h"
#include "ui/QmlSingleton.h"

#include "SemanticPalette.h"
#include "AssetChannel.h"
#include "capture/CaptureClock.h"
#include "capture/CaptureController.h"
#include "capture/DayBinder.h"
#include "ArtworkEnsure.h"
#include "IPipelineLog.h"
#include "AshoreWindow.h"
#include "DayEventStore.h"
#include "FixtureRepository.h"
#include "HeroResolve.h"
#include "ITripRepository.h"
#include "LastDateStore.h"
#include "SkinController.h"
#include "TripGateViewModel.h"
#include "ChannelState.h"
#include "RecordId.h"
#include "SyncChip.h"

#include <QDebug>
#include <QFile>
#include <QLocale>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <QUuid>

#include <algorithm>

namespace {

// The journal separator, written as a code point so this file stays ASCII and
// no compiler codepage guess can change what is painted. The two sync glyphs
// that used to sit beside it moved to SyncChip.cpp (Brief 13 C4) - one body for
// both screens, so a second screen cannot grow a second glyph table.
const QChar kMiddleDot(0x00B7);

/// K14 first tier: a local cache file URL. Remote URLs never win.
QString localPathFromCacheUrl(const QString &url)
{
    if (url.isEmpty())
        return {};
    if (url.startsWith(QLatin1String("http:")) || url.startsWith(QLatin1String("https:")))
        return {};
    if (!url.startsWith(QLatin1String("file:")))
        return url;
    const QString fromUrl = QUrl(url).toLocalFile();
    if (!fromUrl.isEmpty())
        return fromUrl;
    QString stripped = url;
    if (stripped.startsWith(QLatin1String("file:///")))
        stripped = stripped.mid(8);
    else if (stripped.startsWith(QLatin1String("file://")))
        stripped = stripped.mid(7);
    return stripped;
}

QString usableCacheFileUrl(const QString &url)
{
    const QString path = localPathFromCacheUrl(url);
    if (path.isEmpty() || !QFile::exists(path))
        return {};
    if (url.startsWith(QLatin1String("file:")))
        return QUrl::fromLocalFile(path).toString();
    return QUrl::fromLocalFile(path).toString();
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
    const SkinTokens &tokens = SkinController::instance()->tokens();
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
    , m_occasions(this)
{
    m_pollTimer.setSingleShot(true);
    connect(&m_pollTimer, &QTimer::timeout, this, &TodayViewModel::onPollTimeout);
    connect(SkinController::instance(), &SkinController::skinChanged,
            &m_occasions, &OccasionModel::refreshColors);
}

namespace {

TodayViewModel::CreateAttach g_createAttach = nullptr;

} // namespace

void TodayViewModel::setCreateAttach(CreateAttach fn)
{
    g_createAttach = fn;
}

TodayViewModel *TodayViewModel::create(QQmlEngine *, QJSEngine *)
{
    StartupClock::instance().mark(QStringLiteral("today_create"));
    auto *viewModel = qmlFreshInstance<TodayViewModel>(nullptr);
    auto *repo = FixtureRepository::instance();
    StartupClock::instance().mark(QStringLiteral("fixture_ready"));
    viewModel->setTripRepository(repo);
    StartupClock::instance().mark(QStringLiteral("repo_bound"));
    static DayEventStore dayEvents;
    viewModel->setDayEventStore(&dayEvents);
    if (g_createAttach)
        g_createAttach(viewModel);
    StartupClock::instance().mark(QStringLiteral("today_created"));
    return viewModel;
}

void TodayViewModel::setTripRepository(ITripRepository *repo)
{
    if (m_repo != repo) {
        if (m_repo)
            QObject::disconnect(&m_repo->notifier(), nullptr, this, nullptr);
        m_repo = repo;
        if (m_repo)
            QObject::connect(&m_repo->notifier(), &TripRepositorySignals::changed,
                             this, &TodayViewModel::notifyAll);
    }
    notifyAll();
}

void TodayViewModel::setDayEventStore(DayEventStore *store)
{
    if (m_dayEvents == store)
        return;
    if (m_dayEvents)
        QObject::disconnect(m_dayEvents, nullptr, this, nullptr);
    m_dayEvents = store;
    if (m_dayEvents)
        QObject::connect(m_dayEvents, &DayEventStore::eventsChanged,
                         this, &TodayViewModel::paintDiary);
    paintDiary();
}

QString TodayViewModel::addEvent(const QString &startHhmm, const QString &name,
                                 const QString &note)
{
    if (!m_dayEvents)
        return {};
    const DayRow *day = visibleDayRow();
    if (!day || !day->date.isValid())
        return {};
    const QString trimmed = name.trimmed();
    if (trimmed.isEmpty())
        return {};

    DayEventEntry e;
    e.id = newRecordId();
    e.tripId = TripGateViewModel::instance()->activeTripId();
    e.date = day->date;
    e.start = startHhmm.trimmed();
    e.name = trimmed;
    e.note = note.trimmed();
    e.detail = e.note;
    e.scope = QStringLiteral("Trip"); // TP-16: Scope A only
    e.kind = QStringLiteral("other");
    m_dayEvents->saveEvent(e);
    return e.id;
}

void TodayViewModel::removeEvent(const QString &id)
{
    if (m_dayEvents)
        m_dayEvents->removeEvent(id);
}

void TodayViewModel::setCaptionChannel(AssetChannel *channel)
{
    if (m_captions == channel)
        return;
    if (m_captionSignals)
        QObject::disconnect(m_captionSignals, nullptr, this, nullptr);
    m_captions = channel;
    m_captionSignals = channel ? channel->captionSignals() : nullptr;
    if (m_captionSignals)
        QObject::connect(m_captionSignals, &AssetChannelSignals::changed,
                         this, &TodayViewModel::onCaptionChannelChanged);
    maybeEnsureCaption();
    emit journalChanged();
}

void TodayViewModel::setArtworkChannel(AssetChannel *channel)
{
    if (m_channel == channel)
        return;
    if (m_channelSignals)
        QObject::disconnect(m_channelSignals, nullptr, this, nullptr);
    m_channel = channel;
    m_channelSignals = channel ? channel->channelSignals() : nullptr;
    if (m_channelSignals)
        QObject::connect(m_channelSignals, &AssetChannelSignals::changed,
                         this, &TodayViewModel::onArtworkChannelChanged);
    maybeEnsurePostcard();
    emit journalChanged();
}

void TodayViewModel::setPipelineLog(IPipelineLog *log)
{
    m_log = log;
}

void TodayViewModel::onArtworkChannelChanged()
{
    emit artworkStateChanged();
    emit journalChanged();
    emit detailChanged();
    rememberVisibleHero();
    syncPollTimer();
    logTodayHero();
}

void TodayViewModel::onCaptionChannelChanged()
{
    emit journalChanged();
    syncPollTimer();
}

void TodayViewModel::setBaseUrl(const QString &url)
{
    if (m_baseUrl == url)
        return;
    m_baseUrl = url;
    maybeEnsurePostcard();
    maybeEnsureCaption();
    emit journalChanged();
}

void TodayViewModel::setCacheFileUrl(const QString &url)
{
    if (m_cacheFileUrl == url)
        return;
    m_cacheFileUrl = url;
    emit journalChanged();
}

QString TodayViewModel::artworkState() const
{
    if (m_channel) {
        const QString state = m_channel->artworkState();
        return state.isEmpty() ? QStringLiteral("idle") : state;
    }
    return m_artworkState;
}

QString TodayViewModel::effectiveBaseUrl() const
{
    if (!m_baseUrl.isEmpty())
        return m_baseUrl;
    return AppConfig::fromEnvironment().url;
}

void TodayViewModel::maybeEnsurePostcard()
{
    if (!m_channel || !m_repo)
        return;

    const QString url = effectiveBaseUrl();
    if (!url.isEmpty())
        m_channel->setBaseUrl(url);

    if (m_channel->password().isEmpty()) {
        const AppConfig config = AppConfig::fromEnvironment();
        if (!config.artworkEmail.isEmpty())
            m_channel->setEmail(config.artworkEmail);
        m_channel->setPassword(config.artworkPassword);
    }

    // K5: the repository already chose live, last-good, or fixture rows, so the
    // key is one read and no branch. K12: an empty live title stays empty here
    // and the channel idles on it.
    const DayRow blank;
    const DayRow *day = visibleDayRow();
    const DayRow &visibleDay = day ? *day : blank;
    const QString visible = visibleDay.portTitle;
    m_channel->setVisibleDate(visibleDay.date);
    m_channel->setPortTitle(visible);
    const QString previous = artworkState();
    m_channel->ensurePostcard();
    m_channel->prefetchDayOccasions();
    m_channel->retryPending();
    rememberVisibleHero();
    if (artworkState() != previous)
        emit artworkStateChanged();
    emit journalChanged();
    emit detailChanged();
    syncPollTimer();
    logTodayHero();
    // The calendar the walk keys off can change under the app: the fixture
    // paints first and a live list lands later. Remember which calendar was
    // walked, not merely that one was, or the live days are never prefetched.
    // Set it before the walk so attach cannot re-enter.
    const QString signature = dayListSignature();
    if (m_prefetchedSignature != signature) {
        m_prefetchedSignature = signature;
        prefetchOtherDays();
    }
}

/// Identifies one calendar. Two lists with the same dates and titles key the
/// same prefetch, so a repaint or a swipe re-walks nothing.
QString TodayViewModel::dayListSignature() const
{
    if (!m_repo)
        return QString();
    const QVector<DayRow> days = m_repo->days();
    QString signature = QString::number(days.size());
    for (const DayRow &day : days) {
        signature += QLatin1Char('|') + day.date.toString(Qt::ISODate)
            + QLatin1Char('=') + day.portTitle;
    }
    return signature;
}

void TodayViewModel::prefetchOtherDays()
{
    const DayRow blank;
    const DayRow *visibleRow = visibleDayRow();
    const DayRow &visibleDay = visibleRow ? *visibleRow : blank;
    const QString visible = visibleDay.portTitle;
    const QString previous = artworkState();
    QSet<QString> seenDates;
    // K14: the repository's own calendar - live, last-good, or fixture rows -
    // and the ViewModel does not ask which.
    for (const DayRow &day : m_repo->days()) {
        if (!day.date.isValid() || day.portTitle.trimmed().isEmpty())
            continue;
        const QString iso = day.date.toString(Qt::ISODate);
        if (seenDates.contains(iso))
            continue;
        seenDates.insert(iso);
        if (iso == visibleDay.date.toString(Qt::ISODate))
            continue;
        m_channel->setVisibleDate(day.date);
        m_channel->setPortTitle(day.portTitle);
        m_channel->prefetchPostcard();
    }
    m_channel->setVisibleDate(visibleDay.date);
    m_channel->setPortTitle(visible);
    m_channel->retryPending();
    rememberVisibleHero();
    if (artworkState() != previous)
        emit artworkStateChanged();
    emit journalChanged();
    emit detailChanged();
    syncPollTimer();
    logTodayHero();
}

void TodayViewModel::maybeEnsureCaption()
{
    if (!m_captions || !m_repo)
        return;

    const QString url = effectiveBaseUrl();
    if (!url.isEmpty())
        m_captions->setBaseUrl(url);

    const AppConfig config = AppConfig::fromEnvironment();
    if (!config.artworkEmail.isEmpty())
        m_captions->setEmail(config.artworkEmail);
    if (m_channel && !m_channel->password().isEmpty())
        m_captions->setPassword(m_channel->password());
    else if (m_captions->password().isEmpty())
        m_captions->setPassword(config.artworkPassword);

    // K12: the caption is day-keyed, so an empty live title still gets one.
    const DayRow *day = visibleDayRow();
    m_captions->setVisibleDate(day ? day->date : QDate());
    m_captions->ensureHeroCaption();
    syncPollTimer();
}

void TodayViewModel::syncPollTimer()
{
    const bool artRequesting =
        m_channel
        && (m_channel->artworkState() == QLatin1String("requesting")
            || m_channel->isPolling());
    const bool capRequesting =
        m_captions && m_captions->captionState() == QLatin1String("requesting");
    if (artRequesting)
        m_pollTimer.start(m_channel->pollIntervalMs());
    else if (capRequesting)
        m_pollTimer.start(m_captions->pollIntervalMs());
    else
        m_pollTimer.stop();
}

void TodayViewModel::onPollTimeout()
{
    if (m_captions)
        m_captions->tick();
    if (!m_channel) {
        emit journalChanged();
        syncPollTimer();
        return;
    }
    m_channel->tick();
    m_channel->retryPending();
    if (m_channel->isPolling())
        m_channel->prefetchDayOccasions();
    rememberVisibleHero();
    emit journalChanged();
    emit artworkStateChanged();
    emit detailChanged();
    syncPollTimer();
    logTodayHero();
}

void TodayViewModel::setArtworkState(const QString &state)
{
    if (m_artworkState == state)
        return;
    m_artworkState = state;
    emit artworkStateChanged();
    emit journalChanged();
}

/// The one day every getter formats. The repository has already applied the K5
/// source order, so no getter asks which source answered.
const DayRow *TodayViewModel::visibleDayRow() const
{
    return m_repo ? m_repo->visibleDay() : nullptr;
}

// Brief 11 K13 / K22. The diary repaint, and nothing else: the repository has
// already chosen live, last-good or fixture rows (K5), so there is one read and
// no branch on the source here.
//
// K22 decides the open sheet. A silent 60 s refresh must not close a sheet the
// traveler is reading, so the row is followed by its id, not by its index - the
// curator may have deleted the row above it. A day flip closes the sheet even
// when every id still exists, and a fixture list has no ids at all, so a live
// list replacing it closes the sheet rather than landing on a stranger.
void TodayViewModel::paintDiary()
{
    const DayRow *day = visibleDayRow();
    const QDate paintedDate = day ? day->date : QDate();
    const bool sameDay = paintedDate.isValid() && paintedDate == m_paintedDate;
    QString previousId;
    if (const Occasion *open = m_occasions.at(m_selectedOccasion))
        previousId = open->id;

    QVector<Occasion> merged = m_repo ? m_repo->occasions() : QVector<Occasion>{};

    // TP-15 / TP-17: merge traveler-authored Scope A rows into the diary.
    if (m_dayEvents && paintedDate.isValid()) {
        const QString tripId = TripGateViewModel::instance()->activeTripId();
        for (const DayEventEntry &e : m_dayEvents->forDate(paintedDate, tripId))
            merged.append(e.toOccasion());
        std::sort(merged.begin(), merged.end(), [](const Occasion &a, const Occasion &b) {
            if (a.start != b.start)
                return a.start < b.start;
            return a.time < b.time;
        });
    }
    m_occasions.setRows(merged);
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
    // A sheet that survived the repaint still wants its plate, and nothing else
    // will ask for it until the next tap.
    maybeEnsureSelectedOccasion();
}

// K25: every step here is projection. No step performs I/O, no step asks the
// repository to refresh, and no flag guards re-entry.
void TodayViewModel::notifyAll()
{
    paintDiary();
    maybeEnsurePostcard();
    maybeEnsureCaption();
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
    if (m_captions) {
        const QString live = m_captions->cachedText();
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

void TodayViewModel::rememberVisibleHero()
{
    if (!m_channel || !m_repo)
        return;
    // K27: the day's portName, whichever source produced it. On the fixture the
    // repository's own first-comma split fills that field, so there is one rule
    // here and no branch; on a live 2026-10-05 it is empty, and a fixture-keyed
    // memory would still be claiming Atlantic crossing.
    const QString visiblePort = visiblePortName();
    if (m_channel->portName() != visiblePort)
        return;
    const QString url = usableCacheFileUrl(m_channel->cachedFileUrl());
    if (!url.isEmpty()) {
        m_visibleHeroUrl = url;
        m_visibleHeroPort = visiblePort;
        return;
    }
    if (m_visibleHeroPort != visiblePort) {
        m_visibleHeroUrl.clear();
        m_visibleHeroPort = visiblePort;
    }
}

void TodayViewModel::logTodayHero()
{
    QString path = heroSource();
    if (path.isEmpty() && !m_visibleHeroUrl.isEmpty())
        path = m_visibleHeroUrl;
    if (path.isEmpty() && m_channel)
        path = m_channel->cachedFileUrl();
    const QString detail = artworkState() + QLatin1Char(' ') + path;
    if (m_log)
        m_log->write(QStringLiteral("today-hero"), detail);
    qInfo().noquote() << QStringLiteral("today-hero") << artworkState() << path;
}

/// The port the repository says is on screen (Brief 10 PR 5).
QString TodayViewModel::visiblePortName() const
{
    const DayRow *day = visibleDayRow();
    return day ? day->portName : QString();
}

QString TodayViewModel::heroSource() const
{
    if (!m_repo)
        return QString();
    const TripData &trip = m_repo->snapshot().visible;
    const QString visiblePort = visiblePortName();
    QString cached;
    if (m_channel && m_channel->portName() == visiblePort)
        cached = usableCacheFileUrl(m_channel->cachedFileUrl());
    if (cached.isEmpty() && m_visibleHeroPort == visiblePort)
        cached = usableCacheFileUrl(m_visibleHeroUrl);
    if (cached.isEmpty())
        cached = usableCacheFileUrl(m_cacheFileUrl);
    if (!cached.isEmpty())
        return cached;
    // Live channel: missing approved file is empty, never a bundled postcard.
    if (!effectiveBaseUrl().isEmpty())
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
    if (!day || !day->date.isValid())
        return false;
    if (day->portName.trimmed().isEmpty())
        return false;
    return day->kind == QLatin1String("port")
        || day->kind == QLatin1String("embark")
        || day->kind == QLatin1String("disembark");
}

QString TodayViewModel::portName() const
{
    return visiblePortName();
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
    maybeEnsureSelectedOccasion();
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

    QString cached;
    if (m_channel) {
        // C40: the plate is keyed on the visible day's calendar date, the same
        // day this occasion is painted under, never on that day's record id.
        const DayRow *day = visibleDayRow();
        const QDate date = day ? day->date : QDate();
        const QString start = occasion->start.isEmpty()
            ? ArtworkEnsure::startFromTime(occasion->time)
            : occasion->start;
        if (!occasion->id.isEmpty())
            cached = usableCacheFileUrl(
                m_channel->cachedFileUrlFor(
                    ArtworkEnsure::occasionSubjectKey(
                        ArtworkEnsure::getUniqueID(occasion->id))));
        if (cached.isEmpty() && date.isValid() && !occasion->name.isEmpty())
            cached = usableCacheFileUrl(
                m_channel->cachedFileUrlForOccasion(date, start, occasion->name));
    }
    if (!cached.isEmpty())
        return cached;
    // Live channel: a missing approved file is empty, never a bundled plate.
    // Same rule as heroSource(). JournalPhoto paints its own flat plate on an
    // empty url, so an empty answer leaves no hole under the tape.
    if (!effectiveBaseUrl().isEmpty())
        return QString();
    if (m_repo && !occasion->artworkKey.isEmpty()) {
        const ArtworkEntry entry = m_repo->snapshot().artwork.value(occasion->artworkKey);
        if (!entry.file.isEmpty())
            return QStringLiteral("qrc:/qt/qml/TripPlanner/assets/artwork/") + entry.file;
    }
    return QStringLiteral("qrc:/qt/qml/TripPlanner/assets/placeholders/plate_port.webp");
}

void TodayViewModel::maybeEnsureSelectedOccasion()
{
    if (!m_channel || !m_repo)
        return;
    const Occasion *occasion = m_occasions.at(m_selectedOccasion);
    if (!occasion)
        return;
    const QString url = effectiveBaseUrl();
    if (!url.isEmpty())
        m_channel->setBaseUrl(url);
    const QString dayId =
        occasion->dayId.isEmpty() ? m_channel->dayId() : occasion->dayId;
    const DayRow *day = visibleDayRow();
    const QString start = occasion->start.isEmpty()
        ? ArtworkEnsure::startFromTime(occasion->time)
        : occasion->start;
    m_channel->ensureOccasion(
        occasion->id,
        dayId,
        day ? day->date : QDate(),
        start,
        occasion->name,
        m_channel->dayScope());
    emit detailChanged();
}

QString TodayViewModel::closeLabel() const
{
    return QStringLiteral("Close");
}

void TodayViewModel::selectPrevDay()
{
    if (m_repo)
        m_repo->selectPrevDay();
    if (const DayRow *day = visibleDayRow())
        LastDateStore::save(day->date);
}

void TodayViewModel::selectNextDay()
{
    if (m_repo)
        m_repo->selectNextDay();
    if (const DayRow *day = visibleDayRow())
        LastDateStore::save(day->date);
}

void TodayViewModel::selectLiveDay()
{
    if (m_repo)
        m_repo->selectLiveDay();
    if (const DayRow *day = visibleDayRow())
        LastDateStore::save(day->date);
}

void TodayViewModel::selectDate(const QDate &date)
{
    if (m_repo)
        m_repo->selectDate(date);
    LastDateStore::save(date);
    notifyAll();
}

void TodayViewModel::restoreLastDate()
{
    const QDate lastDate = LastDateStore::load();
    if (lastDate.isValid() && m_repo) {
        m_repo->selectDate(lastDate);
        notifyAll();
    }
}

bool TodayViewModel::canGoPrev() const
{
    return m_repo && m_repo->snapshot().canGoPrev;
}

bool TodayViewModel::canGoNext() const
{
    return m_repo && m_repo->snapshot().canGoNext;
}

bool TodayViewModel::isLiveDay() const
{
    return m_repo && m_repo->snapshot().isLiveDay;
}
