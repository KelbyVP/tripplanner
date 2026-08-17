#include "FixtureRepository.h"

#include "FixtureTrip.h"

#include <QObject>
#include <QtGlobal>

int TripRefreshPolicy::scaledFloorMs() const
{
    const int base = floorMs < 0 ? 0 : floorMs;
    if (metered == Metered::No)
        return base;
    return base * kMeteredFactor;
}

int TripRefreshPolicy::intervalMs() const
{
    return backoffMs > 0 ? backoffMs : scaledFloorMs();
}

bool TripRefreshPolicy::preferTextBeforeBytes() const
{
    return metered != Metered::No;
}

bool TripRefreshPolicy::timerRuns(SyncState state) const
{
    return state != SyncState::Offline;
}

void TripRefreshPolicy::noteFailure()
{
    const int floor = scaledFloorMs();
    const int start = backoffMs > 0 ? backoffMs : floor;
    const qint64 doubled = static_cast<qint64>(start) * 2;
    backoffMs = doubled > kCeilingMs ? kCeilingMs : static_cast<int>(doubled);
    if (backoffMs < floor)
        backoffMs = floor;
}

void TripRefreshPolicy::noteSuccess()
{
    backoffMs = 0;
}

FixtureRepository::FixtureRepository(FixtureTrip *trip)
{
    setTrip(trip);
}

FixtureRepository *FixtureRepository::instance()
{
    static FixtureRepository *const repo =
        new FixtureRepository(FixtureTrip::instance());
    return repo;
}

void FixtureRepository::setTrip(FixtureTrip *trip)
{
    if (m_trip == trip) {
        rebuild();
        return;
    }
    if (m_trip)
        QObject::disconnect(m_trip, nullptr, &m_notifier, nullptr);
    m_trip = trip;
    if (m_trip) {
        QObject::connect(m_trip, &FixtureTrip::tripChanged, &m_notifier, [this] {
            rebuild();
            emit m_notifier.changed();
        });
    }
    rebuild();
    emit m_notifier.changed();
}

void FixtureRepository::setState(SyncState state)
{
    if (m_state == state)
        return;
    m_state = state;
    if (m_state == SyncState::Offline)
        m_restartedAfterOffline = false;
}

void FixtureRepository::onConnectivityChanged()
{
    if (m_state != SyncState::Offline)
        return;
    m_state = hasVisibleData() ? SyncState::Ready : SyncState::Idle;
    m_restartedAfterOffline = true;
}

bool FixtureRepository::preferTextBeforeBytes() const
{
    return m_policy.preferTextBeforeBytes();
}

TripRepositorySignals &FixtureRepository::notifier()
{
    return m_notifier;
}

const TripSnapshot &FixtureRepository::snapshot() const
{
    return m_snapshot;
}

const DayRow *FixtureRepository::visibleDay() const
{
    return m_hasDay ? &m_day : nullptr;
}

QVector<Occasion> FixtureRepository::occasions() const
{
    return m_snapshot.visible.occasions;
}

bool FixtureRepository::selectDate(QDate date)
{
    return m_trip && m_trip->selectDate(date);
}

bool FixtureRepository::selectPrevDay()
{
    return m_trip && m_trip->selectPrevDay();
}

bool FixtureRepository::selectNextDay()
{
    return m_trip && m_trip->selectNextDay();
}

bool FixtureRepository::selectLiveDay()
{
    return m_trip && m_trip->selectLiveDay();
}

void FixtureRepository::refresh()
{
    rebuild();
    emit m_notifier.changed();
}

Source FixtureRepository::source() const
{
    return Source::Fixture;
}

SyncState FixtureRepository::state() const
{
    return m_state;
}

QDateTime FixtureRepository::asOf() const
{
    return {};
}

RepoError FixtureRepository::lastError() const
{
    return {};
}

bool FixtureRepository::isChecklistMember() const
{
    return hasVisibleData();
}

bool FixtureRepository::canEditChecklist() const
{
    return false;
}

QString FixtureRepository::enqueue(const FieldWrite &)
{
    return {};
}

QVector<WriteReceipt> FixtureRepository::pending() const
{
    return {};
}

void FixtureRepository::rebuild()
{
    m_snapshot = {};
    m_day = {};
    m_hasDay = false;
    if (!m_trip) {
        m_state = SyncState::Idle;
        return;
    }
    m_snapshot.visible = m_trip->data();
    m_snapshot.days = m_trip->days();
    m_snapshot.artwork = m_trip->manifest();
    m_snapshot.captions = m_trip->captionsManifest();
    m_snapshot.canGoPrev = m_trip->canGoPrev();
    m_snapshot.canGoNext = m_trip->canGoNext();
    m_snapshot.isLiveDay = m_trip->isLiveDay();
    m_hasDay = hasVisibleData();
    if (m_hasDay)
        m_day = dayRowFrom(m_snapshot.visible);
    if (m_state != SyncState::Offline)
        m_state = m_hasDay ? SyncState::Ready : SyncState::Idle;
}

bool FixtureRepository::hasVisibleData() const
{
    if (!m_trip)
        return false;
    return !m_snapshot.days.isEmpty()
        || m_snapshot.visible.date.isValid()
        || !m_snapshot.visible.portTitle.isEmpty();
}
