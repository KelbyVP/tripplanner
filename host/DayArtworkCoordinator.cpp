#include "DayArtworkCoordinator.h"

#include "AppConfig.h"
#include "ArtworkEnsure.h"
#include "ArtworkPipelineLog.h"
#include "AssetChannel.h"
#include "HeroSourceResolver.h"
#include "IPipelineLog.h"
#include "ITripRepository.h"

#include <QDebug>
#include <QSet>

#include <cstddef>

// The concrete pipeline log stays with the coordinator. Today writes through
// this type and does not include the header.
static_assert(sizeof(ArtworkPipelineLog) > 0, "pipeline log type");

DayArtworkCoordinator::DayArtworkCoordinator(QObject *parent)
    : QObject(parent)
{
    m_pollTimer.setSingleShot(true);
    connect(&m_pollTimer, &QTimer::timeout, this, &DayArtworkCoordinator::poll);
}

void DayArtworkCoordinator::setPaintedHero(std::function<QString()> paintedHero)
{
    m_paintedHero = std::move(paintedHero);
}

void DayArtworkCoordinator::setRepository(ITripRepository *repo)
{
    m_repo = repo;
}

void DayArtworkCoordinator::setCaptionChannel(AssetChannel *channel)
{
    if (m_captions == channel)
        return;
    if (m_captionSignals)
        QObject::disconnect(m_captionSignals, nullptr, this, nullptr);
    m_captions = channel;
    m_captionSignals = channel ? channel->captionSignals() : nullptr;
    if (m_captionSignals)
        QObject::connect(m_captionSignals, &AssetChannelSignals::changed,
                         this, &DayArtworkCoordinator::onCaptionChannelChanged);
    ensureCaption();
    emit journalChanged();
}

void DayArtworkCoordinator::setArtworkChannel(AssetChannel *channel)
{
    if (m_channel == channel)
        return;
    if (m_channelSignals)
        QObject::disconnect(m_channelSignals, nullptr, this, nullptr);
    m_channel = channel;
    m_channelSignals = channel ? channel->channelSignals() : nullptr;
    if (m_channelSignals)
        QObject::connect(m_channelSignals, &AssetChannelSignals::changed,
                         this, &DayArtworkCoordinator::onArtworkChannelChanged);
    ensurePostcard();
    emit journalChanged();
}

void DayArtworkCoordinator::setPipelineLog(IPipelineLog *log)
{
    m_log = log;
}

void DayArtworkCoordinator::onArtworkChannelChanged()
{
    emit artworkStateChanged();
    emit journalChanged();
    emit detailChanged();
    rememberVisibleHero();
    syncPollTimer();
    logTodayHero(m_paintedHero ? m_paintedHero() : QString());
}

void DayArtworkCoordinator::onCaptionChannelChanged()
{
    emit journalChanged();
    syncPollTimer();
}

void DayArtworkCoordinator::setBaseUrl(const QString &url)
{
    if (m_baseUrl == url)
        return;
    m_baseUrl = url;
    ensurePostcard();
    ensureCaption();
    emit journalChanged();
}

void DayArtworkCoordinator::setCacheFileUrl(const QString &url)
{
    if (m_cacheFileUrl == url)
        return;
    m_cacheFileUrl = url;
    emit journalChanged();
}

bool DayArtworkCoordinator::hasArtworkChannel() const
{
    return m_channel != nullptr;
}

bool DayArtworkCoordinator::hasCaptionChannel() const
{
    return m_captions != nullptr;
}

QString DayArtworkCoordinator::artworkState() const
{
    if (m_channel) {
        const QString state = m_channel->artworkState();
        return state.isEmpty() ? QStringLiteral("idle") : state;
    }
    return m_artworkState;
}

void DayArtworkCoordinator::setArtworkState(const QString &state)
{
    if (m_artworkState == state)
        return;
    m_artworkState = state;
    emit artworkStateChanged();
    emit journalChanged();
}

QString DayArtworkCoordinator::effectiveBaseUrl() const
{
    if (!m_baseUrl.isEmpty())
        return m_baseUrl;
    return AppConfig::fromEnvironment().url;
}

QString DayArtworkCoordinator::cachedCaption() const
{
    return m_captions ? m_captions->cachedText() : QString();
}

QString DayArtworkCoordinator::cacheFileUrl() const
{
    return m_cacheFileUrl;
}

QString DayArtworkCoordinator::channelPortName() const
{
    return m_channel ? m_channel->portName() : QString();
}

QString DayArtworkCoordinator::channelCachedFileUrl() const
{
    return m_channel ? m_channel->cachedFileUrl() : QString();
}

QString DayArtworkCoordinator::visibleHeroUrl() const
{
    return m_visibleHeroUrl;
}

QString DayArtworkCoordinator::visibleHeroPort() const
{
    return m_visibleHeroPort;
}

QString DayArtworkCoordinator::resolvedOccasionUrl(const Occasion &occasion,
                                                   const QDate &date) const
{
    if (!m_channel)
        return {};
    const QString start = occasion.start.isEmpty()
        ? ArtworkEnsure::startFromTime(occasion.time)
        : occasion.start;
    QString cached;
    if (!occasion.id.isEmpty())
        cached = HeroSourceResolver::usableCacheFileUrl(
            m_channel->cachedFileUrlFor(
                ArtworkEnsure::occasionSubjectKey(
                    ArtworkEnsure::getUniqueID(occasion.id))));
    if (cached.isEmpty() && date.isValid() && !occasion.name.isEmpty())
        cached = HeroSourceResolver::usableCacheFileUrl(
            m_channel->cachedFileUrlForOccasion(date, start, occasion.name));
    return cached;
}

const DayRow *DayArtworkCoordinator::visibleDay() const
{
    return m_repo ? m_repo->visibleDay() : nullptr;
}

QString DayArtworkCoordinator::visiblePortName() const
{
    const DayRow *day = visibleDay();
    return day ? day->portName : QString();
}

void DayArtworkCoordinator::rememberVisibleHero()
{
    if (!m_channel || !m_repo)
        return;
    // K27: the day's portName, whichever source produced it.
    const QString visiblePort = visiblePortName();
    if (m_channel->portName() != visiblePort)
        return;
    const QString url = HeroSourceResolver::usableCacheFileUrl(m_channel->cachedFileUrl());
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

void DayArtworkCoordinator::logTodayHero(const QString &paintedHero)
{
    QString path = paintedHero;
    if (path.isEmpty() && !m_visibleHeroUrl.isEmpty())
        path = m_visibleHeroUrl;
    if (path.isEmpty() && m_channel)
        path = m_channel->cachedFileUrl();
    const QString detail = artworkState() + QLatin1Char(' ') + path;
    if (m_log)
        m_log->write(QStringLiteral("today-hero"), detail);
    qInfo().noquote() << QStringLiteral("today-hero") << artworkState() << path;
}

void DayArtworkCoordinator::ensurePostcard()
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
    const DayRow *day = visibleDay();
    const DayRow &visibleDayRow = day ? *day : blank;
    const QString visible = visibleDayRow.portTitle;
    m_channel->setVisibleDate(visibleDayRow.date);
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
    logTodayHero(m_paintedHero ? m_paintedHero() : QString());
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

QString DayArtworkCoordinator::dayListSignature() const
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

void DayArtworkCoordinator::prefetchOtherDays()
{
    const DayRow blank;
    const DayRow *visibleRow = visibleDay();
    const DayRow &visibleDayRow = visibleRow ? *visibleRow : blank;
    const QString visible = visibleDayRow.portTitle;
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
        if (iso == visibleDayRow.date.toString(Qt::ISODate))
            continue;
        m_channel->setVisibleDate(day.date);
        m_channel->setPortTitle(day.portTitle);
        m_channel->prefetchPostcard();
    }
    m_channel->setVisibleDate(visibleDayRow.date);
    m_channel->setPortTitle(visible);
    m_channel->retryPending();
    rememberVisibleHero();
    if (artworkState() != previous)
        emit artworkStateChanged();
    emit journalChanged();
    emit detailChanged();
    syncPollTimer();
    logTodayHero(m_paintedHero ? m_paintedHero() : QString());
}

void DayArtworkCoordinator::ensureCaption()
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
    const DayRow *day = visibleDay();
    m_captions->setVisibleDate(day ? day->date : QDate());
    m_captions->ensureHeroCaption();
    syncPollTimer();
}

void DayArtworkCoordinator::syncPollTimer()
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

void DayArtworkCoordinator::poll()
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
    logTodayHero(m_paintedHero ? m_paintedHero() : QString());
}

void DayArtworkCoordinator::ensureSelectedOccasion(const Occasion *occasion)
{
    if (!m_channel || !m_repo || !occasion)
        return;
    const QString url = effectiveBaseUrl();
    if (!url.isEmpty())
        m_channel->setBaseUrl(url);
    const QString dayId =
        occasion->dayId.isEmpty() ? m_channel->dayId() : occasion->dayId;
    const DayRow *day = visibleDay();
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

#include "moc_DayArtworkCoordinator.cpp"
