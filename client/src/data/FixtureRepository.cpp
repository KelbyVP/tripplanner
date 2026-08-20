#include "FixtureRepository.h"

FixtureRepository::FixtureRepository(FixtureTrip *trip, TripRepositorySignals *repoSignals)
    : m_trip(trip)
    , m_signals(repoSignals)
{
    bindTrip();
    rebuild();
}

FixtureRepository::~FixtureRepository()
{
    unbindTrip();
}

FixtureRepository *FixtureRepository::instance()
{
    static FixtureRepository *const repo = [] {
        auto *repoSignals = new TripRepositorySignals(nullptr);
        return new FixtureRepository(FixtureTrip::instance(), repoSignals);
    }();
    return repo;
}

TripRepositorySignals *FixtureRepository::repoSignals() const
{
    return m_signals;
}

void FixtureRepository::attach(FixtureTrip *trip)
{
    if (m_trip == trip)
        return;
    unbindTrip();
    m_trip = trip;
    bindTrip();
    rebuild();
    if (m_signals)
        emit m_signals->changed();
}

void FixtureRepository::bindTrip()
{
    if (!m_trip || !m_signals)
        return;
    m_tripConn = QObject::connect(m_trip, &FixtureTrip::tripChanged, m_signals, [this]() {
        rebuild();
        if (m_signals)
            emit m_signals->changed();
    });
}

void FixtureRepository::unbindTrip()
{
    if (m_tripConn)
        QObject::disconnect(m_tripConn);
    m_tripConn = {};
}

void FixtureRepository::rebuild()
{
    m_snapshot = TripSnapshot{};
    m_snapshot.source = Source::Fixture;
    m_snapshot.asOf = QDateTime();
    m_snapshot.lastError = {};
    m_snapshot.isChecklistMember = true;
    m_snapshot.canEditChecklist = true;
    if (!m_trip) {
        m_snapshot.state = SyncState::Idle;
        return;
    }

    const TripData &visible = m_trip->data();
    m_snapshot.header.label = visible.label;
    m_snapshot.header.shipShortName = visible.shipShortName;
    m_snapshot.header.dayCount = visible.dayCount;
    m_snapshot.header.liveDate = visible.liveDate;
    m_snapshot.days = m_trip->days();
    m_snapshot.selectedIndex = 0;
    for (int i = 0; i < m_snapshot.days.size(); ++i) {
        m_snapshot.days[i].label = m_snapshot.header.label;
        m_snapshot.days[i].shipShortName = m_snapshot.header.shipShortName;
        m_snapshot.days[i].dayCount = m_snapshot.header.dayCount;
        m_snapshot.days[i].liveDate = m_snapshot.header.liveDate;
    }
    for (int i = 0; i < m_snapshot.days.size(); ++i) {
        const DayRow &row = m_snapshot.days.at(i);
        if (row.date == visible.date && row.dayNumber == visible.dayNumber
            && row.portTitle == visible.portTitle) {
            m_snapshot.selectedIndex = i;
            break;
        }
    }
    m_snapshot.state = m_snapshot.days.isEmpty() ? SyncState::Idle : SyncState::Ready;
    m_snapshot.artworkByKey = m_trip->manifest();
    m_snapshot.captionByDate = m_trip->captionsManifest();
}

const TripSnapshot &FixtureRepository::snapshot() const
{
    return m_snapshot;
}

const DayRow *FixtureRepository::visibleDay() const
{
    if (m_snapshot.selectedIndex < 0
        || m_snapshot.selectedIndex >= m_snapshot.days.size())
        return nullptr;
    return &m_snapshot.days.at(m_snapshot.selectedIndex);
}

QVector<Occasion> FixtureRepository::occasions() const
{
    const DayRow *day = visibleDay();
    return day ? day->occasions : QVector<Occasion>{};
}

bool FixtureRepository::selectDate(QDate date)
{
    return m_trip && m_trip->selectDate(date);
}

bool FixtureRepository::selectPrevDay()
{
    if (!m_trip || !m_trip->canGoPrev())
        return false;
    m_trip->selectPrevDay();
    return true;
}

bool FixtureRepository::selectNextDay()
{
    if (!m_trip || !m_trip->canGoNext())
        return false;
    m_trip->selectNextDay();
    return true;
}

bool FixtureRepository::selectLiveDay()
{
    if (!m_trip)
        return false;
    if (m_trip->isLiveDay())
        return true;
    m_trip->selectLiveDay();
    return true;
}

void FixtureRepository::refresh()
{
}

Source FixtureRepository::source() const
{
    return m_snapshot.source;
}

SyncState FixtureRepository::state() const
{
    return m_snapshot.state;
}

QDateTime FixtureRepository::asOf() const
{
    return m_snapshot.asOf;
}

RepoError FixtureRepository::lastError() const
{
    return m_snapshot.lastError;
}

bool FixtureRepository::isChecklistMember() const
{
    return m_snapshot.isChecklistMember;
}

bool FixtureRepository::canEditChecklist() const
{
    return m_snapshot.canEditChecklist;
}

QString FixtureRepository::enqueue(const FieldWrite &)
{
    const QString writeId = QStringLiteral("w%1").arg(++m_nextId);
    m_pending.append({writeId, WriteState::Queued, {}});
    if (m_signals)
        emit m_signals->changed();
    return writeId;
}

QVector<WriteReceipt> FixtureRepository::pending() const
{
    return m_pending;
}

// AUTOMOC does not moc TripRepositorySignals from the header alone.
#include "moc_ITripRepository.cpp"
