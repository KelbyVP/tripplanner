#include "FixtureRepository.h"

#include "FixtureTrip.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QObject>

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

QVector<DayRow> FixtureRepository::days() const
{
    return m_days;
}

QVector<Occasion> FixtureRepository::occasions() const
{
    return m_snapshot.visible.occasions;
}

/// Brief 11 K13: the fixture is the miss path, and a miss path never checks,
/// fails, or goes offline. It is idle, and it either has rows or has none.
QString FixtureRepository::occasionState() const
{
    return QStringLiteral("idle");
}

QString FixtureRepository::occasionSource() const
{
    return occasions().isEmpty() ? QStringLiteral("none") : QStringLiteral("fixture");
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
    return m_trip && !m_trip->packingPlans().isEmpty();
}

QJsonArray FixtureRepository::packingPlans() const
{
    if (m_trip && !m_trip->packingPlans().isEmpty())
        return m_trip->packingPlans();
    return {};
}

QJsonObject FixtureRepository::packingItemStates() const
{
    return m_packingItemStates;
}

QString FixtureRepository::packState() const
{
    return QStringLiteral("idle");
}

QString FixtureRepository::packingTravelerId() const
{
    if (!m_packingTravelerId.isEmpty())
        return m_packingTravelerId;
    const QJsonArray plans = packingPlans();
    if (!plans.isEmpty()) {
        const QJsonValue traveler = plans.first().toObject().value(QStringLiteral("traveler"));
        if (traveler.isString())
            return traveler.toString();
        if (traveler.isObject())
            return traveler.toObject().value(QStringLiteral("id")).toString();
    }
    return {};
}

QString FixtureRepository::packingWriteMessage() const
{
    return {};
}

void FixtureRepository::setPackingTravelerId(const QString &travelerId)
{
    if (m_packingTravelerId == travelerId)
        return;
    m_packingTravelerId = travelerId;
    emit m_notifier.changed();
}

void FixtureRepository::setPacked(const QString &itemId, bool packed)
{
    m_packingItemStates.insert(itemId, packed ? QStringLiteral("packed") : QStringLiteral("unpacked"));
    emit m_notifier.changed();
}

void FixtureRepository::refreshPack()
{
    emit m_notifier.changed();
}

QString FixtureRepository::enqueue(const FieldWrite &)
{
    return {};
}

QVector<WriteReceipt> FixtureRepository::pending() const
{
    return {};
}

/// Brief 14 K11 rung 2. No group channel lives here, and "there is no feed" is
/// a different answer from "nobody has shared": it is the one rung on which the
/// authored group rows are honest, because an unconfigured build IS a mockup.
std::optional<GroupFeed> FixtureRepository::groupFeed() const
{
    return std::nullopt;
}

/// K25. The design fixture has nowhere to send a check-in, so every tap is
/// refused - out loud. A traveler who believed the rest of the party could see
/// them is worse off than one who was told the control does nothing here.
void FixtureRepository::shareCheckin(const QString &, std::optional<int>)
{
    m_shareOutcome = QStringLiteral("off");
}

QString FixtureRepository::shareOutcome() const
{
    return m_shareOutcome;
}

void FixtureRepository::rebuild()
{
    m_snapshot = {};
    m_days.clear();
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
    m_days.reserve(m_snapshot.days.size());
    for (const TripData &day : m_snapshot.days)
        m_days.append(dayRowFrom(day));
    m_hasDay = hasVisibleData();
    if (m_hasDay)
        m_day = dayRowFrom(m_snapshot.visible);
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
