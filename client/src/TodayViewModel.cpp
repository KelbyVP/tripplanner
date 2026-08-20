#include "TodayViewModel.h"
#include "AssetChannel.h"
#include "ArtworkPipelineLog.h"
#include "HeroResolve.h"
#include "ITripRepository.h"
#include "SkinController.h"
#include "TripDataParser.h"

#include <QDebug>
#include <QFile>
#include <QLocale>
#include <QSet>
#include <QTimer>
#include <QUrl>

namespace {

/// K14 first tier: a local cache file URL. Remote URLs never win.
QString localPathFromCacheUrl(const QString &url)
{
    if (url.isEmpty())
        return {};
    if (url.startsWith(QLatin1String("http:")) || url.startsWith(QLatin1String("https:")))
        return {};
    if (!url.startsWith(QLatin1String("file:")))
        return url;
    return QUrl(url).toLocalFile();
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

bool overlayIdentity(const DayRow *day)
{
    if (!day)
        return false;
    return !day->placeName.trimmed().isEmpty()
        || !day->country.trimmed().isEmpty()
        || !day->id.isEmpty()
        || !day->scope.isEmpty()
        || !day->vehicleName.isEmpty();
}

/// Empty overlay place does not copy a leftover fixture title onto artwork.
QString postcardTitle(const DayRow *day)
{
    if (!day)
        return {};
    if (overlayIdentity(day) && day->placeName.trimmed().isEmpty())
        return {};
    return day->portTitle;
}

QString visibleHeroPort(const DayRow *day)
{
    if (!day)
        return {};
    if (overlayIdentity(day))
        return day->placeName.trimmed();
    return splitOnce(day->portTitle, QLatin1Char(',')).first;
}

/// TDD-01 :867-870 / :872-874. Fixture never paints the offline glyph.
QString syncChipLabel(Source source, SyncState state, int pendingCount)
{
    if (source == Source::Fixture)
        return {};
    QString glyph;
    bool dotted = false;
    switch (state) {
    case SyncState::Checking:
        glyph = QString::fromUtf8("\xE2\xA4\xBB");
        break;
    case SyncState::Offline:
        glyph = QString::fromUtf8("\xE2\x9B\x85 off");
        dotted = true;
        break;
    case SyncState::Failed:
        glyph = QString::fromUtf8("\xE2\x9A\xA0");
        break;
    case SyncState::Ready:
    case SyncState::Idle:
        if (source != Source::LastGood)
            return {};
        glyph = QString::fromUtf8("\xE2\x9B\x85 off");
        dotted = true;
        break;
    }
    if (pendingCount <= 0)
        return glyph;
    if (dotted)
        return glyph + QStringLiteral(" · %1").arg(pendingCount);
    return glyph + QLatin1Char(' ') + QString::number(pendingCount);
}

bool sameOccasion(const Occasion &a, const Occasion &b)
{
    return a.id == b.id && a.name == b.name && a.note == b.note
        && a.time == b.time && a.clock == b.clock && a.meridiem == b.meridiem
        && a.critical == b.critical && a.eyebrow == b.eyebrow && a.detail == b.detail
        && a.start == b.start && a.dayId == b.dayId && a.kind == b.kind
        && a.end == b.end && a.artworkKey == b.artworkKey;
}

bool sameOccasions(const QVector<Occasion> &a, const OccasionModel &model)
{
    if (a.size() != model.rowCount())
        return false;
    for (int i = 0; i < a.size(); ++i) {
        const Occasion *b = model.at(i);
        if (!b || !sameOccasion(a.at(i), *b))
            return false;
    }
    return true;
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
        return occasion->critical ? tokens.penRed : tokens.navy;
    case NameColorRole:
        return occasion->critical ? tokens.penRed : tokens.ink;
    case MeridiemColorRole:
        return occasion->critical ? tokens.penRed : tokens.muted;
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

void TodayViewModel::setRepository(ITripRepository *repo, TripRepositorySignals *repoSignals)
{
    if (m_repo == repo && m_repoSignals == repoSignals)
        return;
    if (m_repoSignals)
        QObject::disconnect(m_repoSignals, nullptr, this, nullptr);
    m_repo = repo;
    m_repoSignals = repoSignals;
    m_notifiedDate = QDate();
    m_notifiedSelectedIndex = -1;
    m_notified = false;
    m_notifiedPostcardTitle.clear();
    if (m_repoSignals)
        QObject::connect(m_repoSignals, &TripRepositorySignals::changed,
                         this, &TodayViewModel::notifyAll);
    notifyAll();
}

void TodayViewModel::setCaptionChannel(AssetChannel *channel)
{
    if (m_captions == channel)
        return;
    if (m_capChanged)
        QObject::disconnect(m_capChanged, nullptr, this, nullptr);
    m_captions = channel;
    m_capChanged = channel ? channel->channelSignals() : nullptr;
    if (m_capChanged)
        QObject::connect(m_capChanged, &AssetChannelSignals::changed,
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
        const QString state = m_channel->state();
        return state.isEmpty() ? QStringLiteral("idle") : state;
    }
    return m_artworkState;
}

QString TodayViewModel::effectiveBaseUrl() const
{
    if (!m_baseUrl.isEmpty())
        return m_baseUrl;
    return qEnvironmentVariable("TP_URL").trimmed();
}

void TodayViewModel::maybeEnsurePostcard()
{
    if (!m_channel || !m_repo)
        return;

    const QString url = effectiveBaseUrl();
    if (!url.isEmpty())
        m_channel->setBaseUrl(url);

    if (m_channel->password().isEmpty()) {
        const QString email = qEnvironmentVariable("TP_ARTWORK_EMAIL").trimmed();
        if (!email.isEmpty())
            m_channel->setEmail(email);
        m_channel->setPassword(qEnvironmentVariable("TP_ARTWORK_PASSWORD"));
    }

    const DayRow *day = m_repo->visibleDay();
    const QString previous = artworkState();
    m_channel->ensure(AssetJobs::postcardHero(day ? day->date : QDate(),
                                             postcardTitle(day)));
    m_channel->prefetchDayOccasions();
    m_channel->retryPending();
    rememberVisibleHero();
    if (artworkState() != previous)
        emit artworkStateChanged();
    emit journalChanged();
    emit detailChanged();
    syncPollTimer();
    logTodayHero();
    // The first attach walks every other day inline. A deferred walk would
    // leave the rest of the voyage unrequested for a whole event-loop turn,
    // and a headless attach (tests, look-lock) would never walk at all.
    // The flag is set first, so prefetchOtherDays cannot re-enter this branch.
    if (!m_prefetchedAll) {
        m_prefetchedAll = true;
        prefetchOtherDays();
    }
}

void TodayViewModel::prefetchOtherDays()
{
    const DayRow *visibleDay = m_repo->visibleDay();
    const QDate visibleDate = visibleDay ? visibleDay->date : QDate();
    const QString previous = artworkState();
    QSet<QString> seenDates;
    QSet<QString> seenTitles;
    for (const DayRow &day : m_repo->snapshot().days) {
        if (!day.date.isValid())
            continue;
        const QString title = postcardTitle(&day);
        if (title.trimmed().isEmpty())
            continue;
        const QString iso = day.date.toString(Qt::ISODate);
        if (seenDates.contains(iso) || seenTitles.contains(title))
            continue;
        seenDates.insert(iso);
        seenTitles.insert(title);
        if (iso == visibleDate.toString(Qt::ISODate))
            continue;
        m_channel->prefetch(AssetJobs::postcardPrefetch(day.date, title));
    }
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

    const QString email = qEnvironmentVariable("TP_ARTWORK_EMAIL").trimmed();
    if (!email.isEmpty())
        m_captions->setEmail(email);
    if (m_channel && !m_channel->password().isEmpty())
        m_captions->setPassword(m_channel->password());
    else if (m_captions->password().isEmpty())
        m_captions->setPassword(qEnvironmentVariable("TP_ARTWORK_PASSWORD"));

    const DayRow *day = m_repo->visibleDay();
    m_captions->ensure(AssetJobs::captionHero(day ? day->date : QDate()));
    syncPollTimer();
}

void TodayViewModel::syncPollTimer()
{
    const bool artRequesting =
        m_channel
        && (m_channel->state() == QLatin1String("requesting")
            || m_channel->isPolling());
    const bool capRequesting =
        m_captions && m_captions->state() == QLatin1String("requesting");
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

void TodayViewModel::paintDiary(const QVector<Occasion> &rows, const QDate &visible)
{
    QString previousId;
    if (visible == m_notifiedDate) {
        if (const Occasion *sel = m_occasions.at(m_selectedOccasion)) {
            if (!sel->id.isEmpty())
                previousId = sel->id;
        }
    }

    m_occasions.setRows(rows);

    int next = -1;
    if (!previousId.isEmpty()) {
        for (int i = 0; i < rows.size(); ++i) {
            if (rows.at(i).id == previousId) {
                next = i;
                break;
            }
        }
    } else if (visible == m_notifiedDate) {
        bool anyId = false;
        for (const Occasion &row : rows) {
            if (!row.id.isEmpty()) {
                anyId = true;
                break;
            }
        }
        if (!anyId && m_selectedOccasion >= 0 && m_selectedOccasion < rows.size())
            next = m_selectedOccasion;
    }
    m_selectedOccasion = next;
}

void TodayViewModel::notifyAll()
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    const QDate visible = day ? day->date : QDate();
    const int idx = m_repo ? m_repo->snapshot().selectedIndex : -1;
    const QString title = postcardTitle(day);
    const QVector<Occasion> rows = m_repo ? m_repo->occasions() : QVector<Occasion>{};
    // Skip setRows and K22 only when the full occasion vector is unchanged.
    if (m_notified
        && visible == m_notifiedDate
        && idx == m_notifiedSelectedIndex
        && title == m_notifiedPostcardTitle
        && sameOccasions(rows, m_occasions)) {
        emit fixtureChanged();
        emit journalChanged();
        return;
    }

    const int previousSelection = m_selectedOccasion;
    paintDiary(rows, visible);
    maybeEnsurePostcard();
    maybeEnsureCaption();
    if (m_selectedOccasion >= 0)
        maybeEnsureSelectedOccasion();
    emit fixtureChanged();
    emit dateLabelChanged();
    emit journalChanged();
    emit occasionsChanged();
    if (previousSelection != m_selectedOccasion)
        emit selectedOccasionChanged();
    emit detailChanged();
    m_notifiedDate = visible;
    m_notifiedSelectedIndex = idx;
    m_notifiedPostcardTitle = title;
    m_notified = true;
}

QString TodayViewModel::dateLabel() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    if (!day || !day->date.isValid())
        return QString();
    // Voyage date, not the system clock. QLocale::c so banners do not follow the machine.
    return QLocale::c().toString(day->date, QStringLiteral("dddd, MMMM d"));
}

QString TodayViewModel::fixtureBanner() const
{
    if (!m_repo)
        return QString();
    if (const DayRow *day = m_repo->visibleDay())
        return day->label;
    return m_repo->snapshot().header.label;
}

QString TodayViewModel::journalLine() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    if (!day)
        return QString();
    const QString ship = day->vehicleName.isEmpty() ? day->shipShortName : day->vehicleName;
    return QStringLiteral("%1 · day %2 of %3")
        .arg(ship)
        .arg(day->dayNumber)
        .arg(day->dayCount);
}

QString TodayViewModel::syncChip() const
{
    if (!m_repo)
        return {};
    return syncChipLabel(m_repo->source(), m_repo->state(), m_repo->pending().size());
}

QString TodayViewModel::stampPlace() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    if (!day)
        return QString();
    if (overlayIdentity(day) && day->placeName.trimmed().isEmpty())
        return QString();
    if (!day->placeName.trimmed().isEmpty())
        return day->placeName.toUpper();
    return splitOnce(day->portTitle, QLatin1Char(',')).first.toUpper();
}

QString TodayViewModel::stampRegion() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    if (!day)
        return QString();
    if (overlayIdentity(day) && day->placeName.trimmed().isEmpty())
        return QString();
    if (!day->placeName.trimmed().isEmpty())
        return day->country.trimmed().toUpper();
    return splitOnce(day->portTitle, QLatin1Char(',')).second.trimmed().toUpper();
}

QString TodayViewModel::stampDate() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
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
    const DayRow *day = m_repo->visibleDay();
    const QDate date = day ? day->date : QDate();
    if (date.isValid()) {
        const CaptionEntry entry =
            m_repo->snapshot().captionByDate.value(date.toString(QStringLiteral("yyyy-MM-dd")));
        if (!entry.text.isEmpty())
            return entry.text;
    }
    return day ? day->postcardNote : QString();
}

void TodayViewModel::rememberVisibleHero()
{
    if (!m_channel || !m_repo)
        return;
    const DayRow *day = m_repo->visibleDay();
    const QString visiblePort = visibleHeroPort(day);
    if (m_channel->placeName() != visiblePort)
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
    ArtworkPipelineLog::instance().write(QStringLiteral("today-hero"), detail);
    qInfo().noquote() << QStringLiteral("today-hero") << artworkState() << path;
}

QString TodayViewModel::heroSource() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    if (!day)
        return QString();
    QString cached;
    const QString visiblePort = visibleHeroPort(day);
    if (m_channel) {
        if (m_channel->placeName() == visiblePort)
            cached = usableCacheFileUrl(m_channel->cachedFileUrl());
    }
    if (cached.isEmpty()) {
        if (m_visibleHeroPort == visiblePort)
            cached = usableCacheFileUrl(m_visibleHeroUrl);
    }
    if (cached.isEmpty())
        cached = usableCacheFileUrl(m_cacheFileUrl);
    if (!cached.isEmpty())
        return cached;
    // Live channel: missing approved file is empty, never a bundled postcard.
    if (!effectiveBaseUrl().isEmpty())
        return QString();
    const QString rel = resolveHero(*day, m_repo->snapshot().artworkByKey).relativePath;
    if (rel.isEmpty())
        return QString();
    return QStringLiteral("qrc:/qt/qml/TripPlanner/assets/") + rel;
}

QString TodayViewModel::ashoreRange() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    return day ? day->ashoreRange : QString();
}

bool TodayViewModel::hasAshoreRange() const
{
    return !ashoreRange().isEmpty();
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
        QString dayId = occasion->dayId;
        if (dayId.isEmpty())
            dayId = m_channel->dayId();
        const QString start = occasion->start.isEmpty()
            ? AssetKeys::startFromTime(occasion->time)
            : occasion->start;
        if (!dayId.isEmpty() && !occasion->name.isEmpty())
            cached = usableCacheFileUrl(
                m_channel->cachedFileUrlForOccasion(dayId, start, occasion->name));
        if (cached.isEmpty() && !occasion->id.isEmpty())
            cached = usableCacheFileUrl(
                m_channel->cachedFileUrlFor(
                    AssetKeys::occasionSubjectKey(
                        AssetKeys::getUniqueID(occasion->id))));
    }
    if (!cached.isEmpty())
        return cached;
    // Live channel: a missing approved file is empty, never a bundled plate.
    // Same rule as heroSource(). JournalPhoto paints its own flat plate on an
    // empty url, so an empty answer leaves no hole under the tape.
    if (!effectiveBaseUrl().isEmpty())
        return QString();
    if (m_repo && !occasion->artworkKey.isEmpty()) {
        const ArtworkEntry entry = m_repo->snapshot().artworkByKey.value(occasion->artworkKey);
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
    const QString start = occasion->start.isEmpty()
        ? AssetKeys::startFromTime(occasion->time)
        : occasion->start;
    m_channel->ensureOccasion(
        occasion->id,
        dayId,
        start,
        occasion->name,
        m_channel->dayScope());
    emit detailChanged();
}

QString TodayViewModel::closeLabel() const
{
    return QStringLiteral("Close");
}

QString TodayViewModel::toastVoiceStart() const
{
    return QStringLiteral("Recording voice (fixture)");
}

QString TodayViewModel::toastVoiceSaved() const
{
    return QStringLiteral("Voice note saved (fixture)");
}

QString TodayViewModel::toastPhoto() const
{
    return QStringLiteral("Photo (fixture)");
}

QString TodayViewModel::toastVideo() const
{
    return QStringLiteral("Video (fixture)");
}

void TodayViewModel::selectPrevDay()
{
    if (m_repo)
        m_repo->selectPrevDay();
}

void TodayViewModel::selectNextDay()
{
    if (m_repo)
        m_repo->selectNextDay();
}

void TodayViewModel::selectLiveDay()
{
    if (m_repo)
        m_repo->selectLiveDay();
}

bool TodayViewModel::canGoPrev() const
{
    return m_repo && m_repo->snapshot().selectedIndex > 0;
}

bool TodayViewModel::canGoNext() const
{
    if (!m_repo)
        return false;
    const TripSnapshot &snap = m_repo->snapshot();
    return snap.selectedIndex + 1 < snap.days.size();
}

bool TodayViewModel::isLiveDay() const
{
    if (!m_repo)
        return false;
    const DayRow *day = m_repo->visibleDay();
    const QDate live = m_repo->snapshot().header.liveDate;
    return day && live.isValid() && day->date == live;
}
