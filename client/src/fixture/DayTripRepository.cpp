#include "DayTripRepository.h"

#include "AssetChannel.h"
#include "DayIdentityDescriptor.h"
#include "FixtureRepository.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QObject>

namespace {

const QString kIdle = QStringLiteral("idle");
const QString kChecking = QStringLiteral("checking");
const QString kReady = QStringLiteral("ready");
const QString kOffline = QStringLiteral("offline");
const QString kFailed = QStringLiteral("failed");

} // namespace

DayTripRepository::DayTripRepository(FixtureRepository *fixture, AssetChannel *channel,
                                     const QString &cacheRoot)
    : m_fixture(fixture)
    , m_channel(channel)
    , m_daysCache(cacheRoot)
    , m_assetCache(cacheRoot)
{
    m_descriptor = dayIdentityDescriptor();
    m_descriptor.cache.store = &m_assetCache;
    if (m_channel) {
        QObject::connect(m_channel, &AssetChannel::jobChanged, &m_notifier, [this] {
            onChannelChanged();
        });
    }
    rebuildFromFixture();
}

void DayTripRepository::setBaseUrl(const QString &url)
{
    m_baseUrl = url.trimmed();
    if (m_channel)
        m_channel->setBaseUrl(m_baseUrl);
    onConfigChanged();
}

void DayTripRepository::setEmail(const QString &email)
{
    if (m_channel)
        m_channel->setEmail(email);
}

void DayTripRepository::setPassword(const QString &password)
{
    m_password = password;
    if (m_channel)
        m_channel->setPassword(password);
    onConfigChanged();
}

void DayTripRepository::setCacheRoot(const QString &path)
{
    m_daysCache = DayIdentityCache(path);
    m_assetCache = AssetCache(path);
    m_descriptor.cache.store = &m_assetCache;
    m_triedLastGood = false;
}

void DayTripRepository::setTripId(const QString &id)
{
    if (m_channel)
        m_channel->setTripId(id);
    if (configured())
        startFetch(true);
}

void DayTripRepository::setReservation(const QString &reservation)
{
    if (m_channel)
        m_channel->setReservation(reservation);
    if (configured())
        startFetch(true);
}

void DayTripRepository::setLiveDateOverride(const QDate &date)
{
    m_liveDateOverride = date;
    if (m_channel)
        m_channel->setLiveDateOverride(date);
    if (m_hasOverlay) {
        const QDate beforeLive = m_snapshot.visible.liveDate;
        const bool beforeIsLive = m_snapshot.isLiveDay;
        applyOverlay(m_source, m_state);
        if (m_snapshot.visible.liveDate != beforeLive || m_snapshot.isLiveDay != beforeIsLive)
            emit m_notifier.changed();
    }
    if (configured())
        startFetch(true);
}

TripRepositorySignals &DayTripRepository::notifier()
{
    return m_notifier;
}

const TripSnapshot &DayTripRepository::snapshot() const
{
    return m_snapshot;
}

const DayRow *DayTripRepository::visibleDay() const
{
    return m_hasDay ? &m_day : nullptr;
}

QVector<Occasion> DayTripRepository::occasions() const
{
    return m_snapshot.visible.occasions;
}

bool DayTripRepository::selectDate(QDate date)
{
    if (!date.isValid())
        return false;
    if (m_hasOverlay) {
        const int idx = indexOfDate(date);
        if (idx < 0)
            return false;
        if (idx == m_selected)
            return true;
        m_selected = idx;
        applyOverlay(m_source, m_state);
        emit m_notifier.changed();
        return true;
    }
    const QDate before = m_hasDay ? m_day.date : QDate();
    if (!m_fixture || !m_fixture->selectDate(date))
        return false;
    rebuildFromFixture();
    if (m_hasDay && m_day.date != before)
        emit m_notifier.changed();
    return true;
}

bool DayTripRepository::selectPrevDay()
{
    if (m_hasOverlay) {
        if (m_selected <= 0)
            return false;
        --m_selected;
        applyOverlay(m_source, m_state);
        emit m_notifier.changed();
        return true;
    }
    if (!m_fixture || !m_fixture->selectPrevDay())
        return false;
    rebuildFromFixture();
    emit m_notifier.changed();
    return true;
}

bool DayTripRepository::selectNextDay()
{
    if (m_hasOverlay) {
        if (m_selected + 1 >= m_overlay.days.size())
            return false;
        ++m_selected;
        applyOverlay(m_source, m_state);
        emit m_notifier.changed();
        return true;
    }
    if (!m_fixture || !m_fixture->selectNextDay())
        return false;
    rebuildFromFixture();
    emit m_notifier.changed();
    return true;
}

bool DayTripRepository::selectLiveDay()
{
    if (m_hasOverlay) {
        const int live = indexOfLiveDate();
        if (live == m_selected)
            return false;
        m_selected = live;
        applyOverlay(m_source, m_state);
        emit m_notifier.changed();
        return true;
    }
    if (!m_fixture || !m_fixture->selectLiveDay())
        return false;
    rebuildFromFixture();
    emit m_notifier.changed();
    return true;
}

void DayTripRepository::refresh()
{
    startFetch(true);
}

Source DayTripRepository::source() const
{
    return m_source;
}

SyncState DayTripRepository::state() const
{
    return m_state;
}

QDateTime DayTripRepository::asOf() const
{
    return m_asOf;
}

RepoError DayTripRepository::lastError() const
{
    return m_error;
}

bool DayTripRepository::isChecklistMember() const
{
    return m_hasDay;
}

bool DayTripRepository::canEditChecklist() const
{
    return false;
}

QString DayTripRepository::enqueue(const FieldWrite &)
{
    return {};
}

QVector<WriteReceipt> DayTripRepository::pending() const
{
    return {};
}

bool DayTripRepository::configured() const
{
    return m_channel && !m_baseUrl.isEmpty() && !m_password.isEmpty();
}

QDate DayTripRepository::resolvedLiveDate() const
{
    if (m_liveDateOverride.isValid())
        return m_liveDateOverride;
    if (m_fixture && m_fixture->snapshot().visible.liveDate.isValid())
        return m_fixture->snapshot().visible.liveDate;
    if (m_hasOverlay && m_overlay.liveDate.isValid())
        return m_overlay.liveDate;
    return {};
}

QDate DayTripRepository::selectedDate() const
{
    if (m_hasOverlay && m_selected >= 0 && m_selected < m_overlay.days.size())
        return m_overlay.days.at(m_selected).date;
    if (m_hasDay)
        return m_day.date;
    return {};
}

int DayTripRepository::indexOfDate(const QDate &date) const
{
    for (int i = 0; i < m_overlay.days.size(); ++i) {
        if (m_overlay.days.at(i).date == date)
            return i;
    }
    return -1;
}

int DayTripRepository::indexOfLiveDate() const
{
    const int live = indexOfDate(resolvedLiveDate());
    return live >= 0 ? live : 0;
}

void DayTripRepository::onConfigChanged()
{
    if (!configured()) {
        goIdle();
        emit m_notifier.changed();
        return;
    }
    const bool fromUnconfigured = m_state == SyncState::Idle;
    loadLastGoodIfNeeded();
    startFetch(fromUnconfigured);
}

void DayTripRepository::onChannelChanged()
{
    const QString st = m_channel->identityState();
    const QString text = m_channel->identityText();
    const QString err = m_channel->identityError();
    // Ignore a jobChanged that does not change identity. The session
    // channel is shared with artwork, so a postcard tick must not
    // re-enter notifyAll.
    if (st == m_seenIdentityState && text == m_seenIdentityText
        && err == m_seenIdentityError)
        return;
    m_seenIdentityState = st;
    m_seenIdentityText = text;
    m_seenIdentityError = err;
    if (st.isEmpty() || st == kChecking)
        return;
    m_fetching = false;
    if (st == kReady) {
        DayIdentitySnapshot snap;
        if (!DayIdentityCache::fromServerJson(
                QJsonDocument::fromJson(m_channel->identityText().toUtf8()).object(),
                &snap)
            || snap.days.isEmpty()) {
            m_error.code = QStringLiteral("empty days");
            applyOverlay(m_hasOverlay ? Source::LastGood : Source::Fixture,
                         SyncState::Failed);
            emit m_notifier.changed();
            return;
        }
        const QDate keep = selectedDate();
        m_overlay = snap;
        m_hasOverlay = true;
        m_daysCache.write(snap);
        const int kept = indexOfDate(keep);
        m_selected = kept >= 0 ? kept : indexOfLiveDate();
        m_error = {};
        m_asOf = QDateTime::currentDateTimeUtc();
        applyOverlay(Source::Live, SyncState::Ready);
        emit m_notifier.changed();
        return;
    }
    if (st == kFailed) {
        m_error.code = m_channel->identityError();
        applyOverlay(m_hasOverlay ? Source::LastGood : Source::Fixture,
                     SyncState::Failed);
        emit m_notifier.changed();
        return;
    }
    if (st == kOffline) {
        m_error = {};
        applyOverlay(m_hasOverlay ? Source::LastGood : Source::Fixture,
                     SyncState::Offline);
        emit m_notifier.changed();
        return;
    }
    if (st == kIdle) {
        goIdle();
        emit m_notifier.changed();
    }
}

void DayTripRepository::goIdle()
{
    m_triedLastGood = false;
    m_hasOverlay = false;
    m_overlay = {};
    m_fetching = false;
    m_error = {};
    m_asOf = {};
    m_selected = 0;
    rebuildFromFixture();
    m_source = Source::Fixture;
    m_state = SyncState::Idle;
    if (m_channel && m_channel->identityState() != kIdle)
        m_channel->ensure(m_descriptor);
}

void DayTripRepository::loadLastGoodIfNeeded()
{
    if (m_triedLastGood)
        return;
    m_triedLastGood = true;
    DayIdentitySnapshot snap;
    if (!m_daysCache.read(&snap))
        return;
    const Source beforeSource = m_source;
    const QDate beforeDate = selectedDate();
    m_overlay = snap;
    m_hasOverlay = true;
    m_selected = indexOfLiveDate();
    applyOverlay(Source::LastGood, SyncState::Checking);
    if (m_source != beforeSource || selectedDate() != beforeDate)
        emit m_notifier.changed();
}

void DayTripRepository::startFetch(bool force)
{
    if (!configured()) {
        goIdle();
        return;
    }
    if (m_fetching)
        return;
    if (!force && m_state == SyncState::Ready && m_hasOverlay && !m_overlay.days.isEmpty())
        return;
    if (m_channel)
        m_channel->setLiveDateOverride(resolvedLiveDate());
    m_fetching = true;
    if (m_state != SyncState::Ready && m_state != SyncState::Checking)
        m_state = SyncState::Checking;
    if (force)
        m_channel->refresh(m_descriptor);
    else
        m_channel->ensure(m_descriptor);
    if (!m_channel->hasInFlightRequest())
        m_fetching = false;
}

void DayTripRepository::applyOverlay(Source source, SyncState state)
{
    m_source = source;
    m_state = state;
    if (!m_hasOverlay || m_overlay.days.isEmpty()) {
        rebuildFromFixture();
        return;
    }
    const QDate live = resolvedLiveDate();
    if (live.isValid())
        m_overlay.liveDate = live;
    if (m_selected < 0)
        m_selected = 0;
    if (m_selected >= m_overlay.days.size())
        m_selected = m_overlay.days.size() - 1;
    const DayIdentityRow &row = m_overlay.days.at(m_selected);
    m_snapshot = {};
    m_snapshot.visible = tripDataFrom(row);
    m_snapshot.days.clear();
    for (const DayIdentityRow &day : m_overlay.days)
        m_snapshot.days.push_back(tripDataFrom(day));
    m_snapshot.canGoPrev = m_selected > 0;
    m_snapshot.canGoNext = m_selected + 1 < m_overlay.days.size();
    m_snapshot.isLiveDay = live.isValid() && row.date == live;
    if (m_fixture) {
        m_snapshot.artwork = m_fixture->snapshot().artwork;
        m_snapshot.captions = m_fixture->snapshot().captions;
        if (m_fixture->selectDate(row.date))
            m_snapshot.visible.occasions = m_fixture->occasions();
    }
    m_day = {};
    m_day.date = row.date;
    m_day.kind = row.kind;
    m_day.portName = row.portName;
    m_day.country = row.country;
    m_day.shipTimeOffsetMin = row.shipTimeOffsetMin;
    m_day.id = row.id;
    m_day.scope = row.scope;
    m_hasDay = true;
}

void DayTripRepository::rebuildFromFixture()
{
    m_snapshot = {};
    m_day = {};
    m_hasDay = false;
    if (!m_fixture)
        return;
    m_snapshot = m_fixture->snapshot();
    if (const DayRow *day = m_fixture->visibleDay()) {
        m_day = *day;
        m_hasDay = true;
    }
}

TripData DayTripRepository::tripDataFrom(const DayIdentityRow &row) const
{
    TripData data;
    data.shipShortName = m_overlay.trip.ship;
    data.dayCount = m_overlay.trip.dayCount;
    data.dayNumber = row.dayNumber;
    data.dayKind = row.kind;
    data.date = row.date;
    data.liveDate = m_overlay.liveDate;
    data.portTitle = row.portTitle;
    data.label.clear();
    return data;
}
