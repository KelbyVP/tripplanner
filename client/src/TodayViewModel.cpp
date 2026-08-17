#include "TodayViewModel.h"
#include "AssetChannel.h"
#include "AssetDescriptor.h"
#include "ArtworkPipelineLog.h"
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

AssetChannel *g_sharedArtwork = nullptr;
AssetChannel *g_sharedCaption = nullptr;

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

void TodayViewModel::setSharedChannels(AssetChannel *artwork, AssetChannel *caption)
{
    g_sharedArtwork = artwork;
    g_sharedCaption = caption;
}

TodayViewModel *TodayViewModel::create(QQmlEngine *, QJSEngine *)
{
    auto *viewModel = new TodayViewModel(nullptr);
    viewModel->setArtworkChannel(g_sharedArtwork);
    viewModel->setCaptionChannel(g_sharedCaption);
    viewModel->setTripRepository(FixtureRepository::instance());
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

void TodayViewModel::setCaptionChannel(AssetChannel *channel)
{
    if (m_captions == channel)
        return;
    if (m_captions && m_captions != m_channel)
        disconnect(m_captions, &AssetChannel::jobChanged, this, nullptr);
    m_captions = channel;
    if (m_captions && m_captions != m_channel)
        connect(m_captions, &AssetChannel::jobChanged, this, [this]() {
            emit journalChanged();
        });
    maybeEnsureCaption();
    emit journalChanged();
}

void TodayViewModel::setArtworkChannel(AssetChannel *channel)
{
    if (m_channel == channel)
        return;
    if (m_channel && m_channel != m_captions)
        disconnect(m_channel, &AssetChannel::jobChanged, this, nullptr);
    m_channel = channel;
    if (m_channel && m_channel != m_captions)
        connect(m_channel, &AssetChannel::jobChanged, this, [this]() {
            rememberVisibleHero();
            emit journalChanged();
            emit artworkStateChanged();
            emit detailChanged();
            logTodayHero();
        });
    maybeEnsurePostcard();
    emit journalChanged();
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

    const TripData &visibleTrip = m_repo->snapshot().visible;
    const QString visible = visibleTrip.portTitle;
    const QString visiblePort = splitOnce(visible, QLatin1Char(',')).first;
    if (m_visibleHeroPort != visiblePort)
        m_visibleHeroUrl.clear();
    m_channel->setVisibleDate(visibleTrip.date);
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
    const TripData &visibleTrip = m_repo->snapshot().visible;
    const QString visible = visibleTrip.portTitle;
    const QString previous = artworkState();
    QSet<QString> seenDates;
    for (const TripData &day : m_repo->snapshot().days) {
        if (!day.date.isValid() || day.portTitle.trimmed().isEmpty())
            continue;
        const QString iso = day.date.toString(Qt::ISODate);
        if (seenDates.contains(iso))
            continue;
        seenDates.insert(iso);
        if (iso == visibleTrip.date.toString(Qt::ISODate))
            continue;
        m_channel->setVisibleDate(day.date);
        m_channel->setPortTitle(day.portTitle);
        m_channel->ensurePostcard();
        m_channel->prefetchDayOccasions();
    }
    m_channel->setVisibleDate(visibleTrip.date);
    m_channel->setPortTitle(visible);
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
    else
        m_captions->setPassword(qEnvironmentVariable("TP_ARTWORK_PASSWORD"));

    m_captions->setVisibleDate(m_repo->snapshot().visible.date);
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
    if (m_channel) {
        m_channel->retryPending();
        if (m_channel->isPolling())
            m_channel->prefetchDayOccasions();
        rememberVisibleHero();
        logTodayHero();
    }
    emit journalChanged();
    emit artworkStateChanged();
    emit detailChanged();
    syncPollTimer();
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
}

QString TodayViewModel::dateLabel() const
{
    if (!m_repo || !m_repo->snapshot().visible.date.isValid())
        return QString();
    // Voyage date, not the system clock. QLocale::c so banners do not follow the machine.
    return QLocale::c().toString(m_repo->snapshot().visible.date, QStringLiteral("dddd, MMMM d"));
}

QString TodayViewModel::fixtureBanner() const
{
    return m_repo ? m_repo->snapshot().visible.label : QString();
}

QString TodayViewModel::journalLine() const
{
    if (!m_repo)
        return QString();
    const TripData &trip = m_repo->snapshot().visible;
    return QStringLiteral("%1 · day %2 of %3")
        .arg(trip.shipShortName)
        .arg(trip.dayNumber)
        .arg(trip.dayCount);
}

QString TodayViewModel::stampPlace() const
{
    if (!m_repo)
        return QString();
    return splitOnce(m_repo->snapshot().visible.portTitle, QLatin1Char(',')).first.toUpper();
}

QString TodayViewModel::stampRegion() const
{
    if (!m_repo)
        return QString();
    return splitOnce(m_repo->snapshot().visible.portTitle, QLatin1Char(',')).second.trimmed().toUpper();
}

QString TodayViewModel::stampDate() const
{
    if (!m_repo || !m_repo->snapshot().visible.date.isValid())
        return QString();
    return QLocale::c().toString(m_repo->snapshot().visible.date, QStringLiteral("dd MMM yyyy")).toUpper();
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
    const QString visiblePort =
        splitOnce(m_repo->snapshot().visible.portTitle, QLatin1Char(',')).first;
    if (m_channel->portName() != visiblePort)
        return;
    const QString url = usableCacheFileUrl(m_channel->cachedFileUrl());
    const QString slug = AssetKeys::slugPart(visiblePort);
    if (!url.isEmpty() && (slug.isEmpty() || url.contains(slug))) {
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
    if (!m_repo)
        return QString();
    const TripData &trip = m_repo->snapshot().visible;
    QString cached;
    if (m_channel) {
        const QString visiblePort =
            splitOnce(trip.portTitle, QLatin1Char(',')).first;
        if (m_channel->portName() == visiblePort) {
            const QString url = usableCacheFileUrl(m_channel->cachedFileUrl());
            const QString slug = AssetKeys::slugPart(visiblePort);
            if (slug.isEmpty() || url.contains(slug))
                cached = url;
        }
    }
    if (cached.isEmpty()) {
        const QString visiblePort =
            splitOnce(trip.portTitle, QLatin1Char(',')).first;
        if (m_visibleHeroPort == visiblePort) {
            const QString url = usableCacheFileUrl(m_visibleHeroUrl);
            const QString slug = AssetKeys::slugPart(visiblePort);
            if (slug.isEmpty() || url.contains(slug))
                cached = url;
        }
    }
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
    return m_repo ? m_repo->snapshot().visible.ashoreRange : QString();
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
        if (!occasion->id.isEmpty())
            cached = usableCacheFileUrl(
                m_channel->cachedFileUrlFor(
                    AssetKeys::occasionSubjectKey(
                        AssetKeys::getUniqueID(occasion->id))));
        if (cached.isEmpty() && !dayId.isEmpty() && !occasion->name.isEmpty())
            cached = usableCacheFileUrl(
                m_channel->cachedFileUrlForOccasion(dayId, start, occasion->name));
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
