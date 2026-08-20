#include "TodayViewModel.h"
#include "ArtworkChannel.h"
#include "ArtworkEnsure.h"
#include "ArtworkPipelineLog.h"
#include "ArtworkSession.h"
#include "CaptionChannel.h"
#include "FixtureRepository.h"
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

TodayViewModel *TodayViewModel::create(QQmlEngine *, QJSEngine *)
{
    auto *viewModel = new TodayViewModel(nullptr);
    auto *session = new ArtworkSession(viewModel);
    session->configureFromEnvironment();
    viewModel->setArtworkChannel(session->channel());
    viewModel->setCaptionChannel(session->captionChannel());
    auto *repo = FixtureRepository::instance();
    viewModel->setRepository(repo, repo->repoSignals());
    return viewModel;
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
    m_notifiedOccasionCount = -1;
    if (m_repoSignals)
        QObject::connect(m_repoSignals, &TripRepositorySignals::changed,
                         this, &TodayViewModel::notifyAll);
    notifyAll();
}

void TodayViewModel::setCaptionChannel(CaptionChannel *channel)
{
    if (m_captions == channel)
        return;
    if (m_captionSignals)
        QObject::disconnect(m_captionSignals, nullptr, this, nullptr);
    m_captions = channel;
    m_captionSignals = channel ? channel->captionSignals() : nullptr;
    if (m_captionSignals)
        QObject::connect(m_captionSignals, &CaptionChannelSignals::changed,
                         this, &TodayViewModel::onCaptionChannelChanged);
    maybeEnsureCaption();
    emit journalChanged();
}

void TodayViewModel::setArtworkChannel(ArtworkChannel *channel)
{
    if (m_channel == channel)
        return;
    if (m_channelSignals)
        QObject::disconnect(m_channelSignals, nullptr, this, nullptr);
    m_channel = channel;
    m_channelSignals = channel ? channel->channelSignals() : nullptr;
    if (m_channelSignals)
        QObject::connect(m_channelSignals, &ArtworkChannelSignals::changed,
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
        const QString state = m_channel->artworkState();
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
    const QString visible = day ? day->portTitle : QString();
    m_channel->setVisibleDate(day ? day->date : QDate());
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
    const QString visible = visibleDay ? visibleDay->portTitle : QString();
    const QDate visibleDate = visibleDay ? visibleDay->date : QDate();
    const QString previous = artworkState();
    QSet<QString> seenDates;
    for (const DayRow &day : m_repo->snapshot().days) {
        if (!day.date.isValid() || day.portTitle.trimmed().isEmpty())
            continue;
        const QString iso = day.date.toString(Qt::ISODate);
        if (seenDates.contains(iso))
            continue;
        seenDates.insert(iso);
        if (iso == visibleDate.toString(Qt::ISODate))
            continue;
        m_channel->setVisibleDate(day.date);
        m_channel->setPortTitle(day.portTitle);
        m_channel->prefetchPostcard();
    }
    m_channel->setVisibleDate(visibleDate);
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

    const QString email = qEnvironmentVariable("TP_ARTWORK_EMAIL").trimmed();
    if (!email.isEmpty())
        m_captions->setEmail(email);
    if (m_channel && !m_channel->password().isEmpty())
        m_captions->setPassword(m_channel->password());
    else if (m_captions->password().isEmpty())
        m_captions->setPassword(qEnvironmentVariable("TP_ARTWORK_PASSWORD"));

    const DayRow *day = m_repo->visibleDay();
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

void TodayViewModel::notifyAll()
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    const QDate visible = day ? day->date : QDate();
    const int idx = m_repo ? m_repo->snapshot().selectedIndex : -1;
    const int n = m_repo ? m_repo->occasions().size() : -1;
    const bool pendingOnly = m_repo
        && visible == m_notifiedDate
        && idx == m_notifiedSelectedIndex
        && n == m_notifiedOccasionCount;
    if (pendingOnly) {
        emit fixtureChanged();
        emit journalChanged();
        return;
    }

    m_occasions.setRows(m_repo ? m_repo->occasions() : QVector<Occasion>{});
    const bool selectionChanged = m_selectedOccasion != -1;
    m_selectedOccasion = -1;
    maybeEnsurePostcard();
    maybeEnsureCaption();
    emit fixtureChanged();
    emit dateLabelChanged();
    emit journalChanged();
    emit occasionsChanged();
    if (selectionChanged)
        emit selectedOccasionChanged();
    emit detailChanged();
    m_notifiedDate = visible;
    m_notifiedSelectedIndex = idx;
    m_notifiedOccasionCount = n;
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
    return QStringLiteral("%1 · day %2 of %3")
        .arg(day->shipShortName)
        .arg(day->dayNumber)
        .arg(day->dayCount);
}

QString TodayViewModel::stampPlace() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    if (!day)
        return QString();
    return splitOnce(day->portTitle, QLatin1Char(',')).first.toUpper();
}

QString TodayViewModel::stampRegion() const
{
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    if (!day)
        return QString();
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
    const QString visiblePort =
        splitOnce(day ? day->portTitle : QString(), QLatin1Char(',')).first;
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
    if (m_channel) {
        const QString visiblePort =
            splitOnce(day->portTitle, QLatin1Char(',')).first;
        if (m_channel->placeName() == visiblePort)
            cached = usableCacheFileUrl(m_channel->cachedFileUrl());
    }
    if (cached.isEmpty()) {
        const QString visiblePort =
            splitOnce(day->portTitle, QLatin1Char(',')).first;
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
            ? ArtworkEnsure::startFromTime(occasion->time)
            : occasion->start;
        if (!dayId.isEmpty() && !occasion->name.isEmpty())
            cached = usableCacheFileUrl(
                m_channel->cachedFileUrlForOccasion(dayId, start, occasion->name));
        if (cached.isEmpty() && !occasion->id.isEmpty())
            cached = usableCacheFileUrl(
                m_channel->cachedFileUrlFor(
                    ArtworkEnsure::occasionSubjectKey(
                        ArtworkEnsure::getUniqueID(occasion->id))));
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
        ? ArtworkEnsure::startFromTime(occasion->time)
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
