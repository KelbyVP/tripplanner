#include "DayTripRepository.h"

#include "AssetChannel.h"
#include "FixtureRepository.h"
#include "SyncPushChannel.h"
#include "SyncPullChannel.h"
#include "TimeDomain.h"
#include "sync/WriteProject.h"
#include "sync/WriteQueue.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QObject>

namespace {

/// Brief 11 K24. Only reached when a descriptor carries no interval of its own.
const int kDefaultOccasionRefreshMs = 60000;

/// Brief 14. Only reached when a descriptor carries no interval of its own.
const int kDefaultGroupRefreshMs = 15000;

/// Brief 11 K23. One Escape sailing is 17 days, so a calendar longer than that
/// is a defect or another trip - either way it must not become a request storm
/// behind one paint.
const int kPrefetchDayCap = 17;

/// Server fields only, and the live path's ONE parse site (Brief 12).
///
/// DayIdentityRow holds the three clocks as the HH:MM strings the server sent,
/// because that row is the wire and the last-good file. DayRow holds them as
/// minutes, because every caller above does arithmetic or formatting. The
/// conversion happens exactly here, through TimeDomain::parseShipHhmm and
/// nothing else, so no ViewModel, painter or cache owns a second parse.
///
/// An unusable clock stays ABSENT rather than becoming 0: 00:00 is midnight,
/// not "no time given" (C13's shape one column over). The three durations copy
/// straight through, because a duration's zero is a real answer.
DayRow rowFrom(const DayIdentityRow &row)
{
    DayRow out;
    out.date = row.date;
    out.kind = row.kind;
    out.portName = row.portName;
    out.country = row.country;
    out.portTitle = row.portTitle;  // composed by projection, K11
    out.dayNumber = row.dayNumber;  // from trips.start, K10
    out.segmentTimeOffsetMin = row.segmentTimeOffsetMin;
    out.tender = row.tender;
    out.tenderOutMin = row.tenderOutMin;
    out.tenderBackMin = row.tenderBackMin;
    out.gangwayQueueMin = row.gangwayQueueMin;
    const int arrival = TimeDomain::parseShipHhmm(row.arrival);
    if (arrival >= 0)
        out.arrivalMin = arrival;
    const int open = TimeDomain::parseShipHhmm(row.gangwayOpen);
    if (open >= 0)
        out.gangwayOpenMin = open;
    const int aboard = TimeDomain::parseShipHhmm(row.allAboardHhmm);
    if (aboard >= 0)
        out.allAboardMin = aboard;
    out.id = row.id;
    out.scope = row.scope;
    return out;
}

SyncState stateOf(const QString &channelState)
{
    if (channelState == QStringLiteral("checking"))
        return SyncState::Checking;
    if (channelState == QStringLiteral("ready"))
        return SyncState::Ready;
    if (channelState == QStringLiteral("offline"))
        return SyncState::Offline;
    if (channelState == QStringLiteral("failed"))
        return SyncState::Failed;
    return SyncState::Idle;
}

int indexOfDate(const QVector<DayIdentityRow> &rows, const QDate &date)
{
    for (int i = 0; i < rows.size(); ++i) {
        if (rows.at(i).date == date)
            return i;
    }
    return -1;
}

} // namespace

DayTripRepository::DayTripRepository(FixtureRepository *fixture, AssetChannel *identity,
                                     AssetChannel *occasions, AssetChannel *group,
                                     AssetChannel *packing)
    : m_fixture(fixture)
    , m_identity(identity)
    , m_occasions(occasions)
    , m_group(group)
    , m_packing(packing)
{
    QObject::connect(&m_fixture->notifier(), &TripRepositorySignals::changed,
                     &m_notifier, [this] {
                         rebuild();
                         emit m_notifier.changed();
                     });
    if (m_identity) {
        QObject::connect(m_identity->channelSignals(), &AssetChannelSignals::changed,
                         &m_notifier, [this] { onIdentityChanged(); });
    }
    if (m_occasions) {
        // Brief 11 K24: the diary answers on its own schedule, and the
        // ViewModel repaints on this one signal. It starts nothing itself.
        QObject::connect(m_occasions->channelSignals(), &AssetChannelSignals::changed,
                         &m_notifier, [this] { onOccasionsChanged(); });
        // K24 again: the timer is the repository's, and its interval is the
        // descriptor's, so the number is stated once.
        m_occasionRefresh.setInterval(m_occasions->descriptor().refreshMs > 0
                                          ? m_occasions->descriptor().refreshMs
                                          : kDefaultOccasionRefreshMs);
        QObject::connect(&m_occasionRefresh, &QTimer::timeout, &m_notifier,
                         [this] { m_occasions->refreshOccasions(); });
        m_occasionRefresh.start();
    }
    if (m_group) {
        // Brief 14. Same shape as the diary above and for the same reason: the
        // card repaints on one signal, and the interval is the descriptor's so
        // the number is stated once. The timer does NOT start here - Leave-by
        // asking for a feed is what starts it (K16).
        QObject::connect(m_group->channelSignals(), &AssetChannelSignals::changed,
                         &m_notifier, [this] { onGroupChanged(); });
        m_groupRefresh.setInterval(m_group->descriptor().refreshMs > 0
                                       ? m_group->descriptor().refreshMs
                                       : kDefaultGroupRefreshMs);
        QObject::connect(&m_groupRefresh, &QTimer::timeout, &m_notifier, [this] {
            ensureGroupStarted();
            m_group->refreshGroup();
        });
    }
    if (m_packing) {
        QObject::connect(m_packing->channelSignals(), &AssetChannelSignals::changed,
                         &m_notifier, [this] { onPackingChanged(); });
    }
    rebuild();
}

int DayTripRepository::occasionRefreshMs() const
{
    return m_occasionRefresh.interval() > 0 ? m_occasionRefresh.interval()
                                            : kDefaultOccasionRefreshMs;
}

void DayTripRepository::setOccasionRefreshMs(int ms)
{
    if (ms <= 0)
        return; // a zero interval is a busy loop, not a faster diary
    m_occasionRefresh.setInterval(ms);
    if (m_occasions)
        m_occasionRefresh.start();
}

QVector<DayIdentityRow> DayTripRepository::identityDays() const
{
    return m_identity ? m_identity->identitySnapshot().days : QVector<DayIdentityRow>{};
}

/// K5 again, for the calendar: one answer, and the caller never asks which
/// source produced it. Live and last-good rows arrive projected; the fixture
/// list arrives through the same dayRowFrom split every fixture day uses.
QVector<DayRow> DayTripRepository::days() const
{
    const QVector<DayIdentityRow> rows = identityDays();
    if (rows.isEmpty())
        return m_fixture->days();
    QVector<DayRow> out;
    out.reserve(rows.size());
    for (const DayIdentityRow &row : rows)
        out.append(rowFrom(row));
    return out;
}

DayIdentityTrip DayTripRepository::trip() const
{
    return m_identity ? m_identity->identitySnapshot().trip : DayIdentityTrip{};
}

TripRepositorySignals &DayTripRepository::notifier()
{
    return m_notifier;
}

const TripSnapshot &DayTripRepository::snapshot() const
{
    ensureStarted();
    return m_snapshot;
}

const DayRow *DayTripRepository::visibleDay() const
{
    ensureStarted();
    return m_hasDay ? &m_day : nullptr;
}

/// Brief 11 K13 source order, resolved once and behind the interface: the
/// diary's own answer when it has one, the date-matched fixture otherwise, and
/// the honest empty day when neither has rows for this date.
///
/// The branch is on the SOURCE, not on the row count. An answered day with no
/// rows (K4 case 2) must paint empty, and falling back to the fixture there
/// would put five authored Halifax lines back on a day the curator emptied.
QVector<Occasion> DayTripRepository::occasions() const
{
    ensureStarted();
    if (m_occasions && m_occasions->occasionSource() != QStringLiteral("none"))
        return m_occasions->occasionRows();
    if (!m_fixtureInSync)
        return {}; // K14: never paint the events of another day
    return m_fixture->occasions();
}

QString DayTripRepository::occasionState() const
{
    ensureStarted(); // K25: any first read starts the day, not only occasions()
    return m_occasions ? m_occasions->occasionState() : m_fixture->occasionState();
}

QString DayTripRepository::occasionSource() const
{
    ensureStarted();
    if (m_occasions && m_occasions->occasionSource() != QStringLiteral("none"))
        return m_occasions->occasionSource();
    if (!m_fixtureInSync)
        return QStringLiteral("none");
    return m_fixture->occasionSource();
}

bool DayTripRepository::selectDate(QDate date)
{
    const QVector<DayIdentityRow> rows = identityDays();
    if (rows.isEmpty())
        return m_fixture->selectDate(date);
    if (indexOfDate(rows, date) < 0)
        return false;
    m_selected = date;
    syncFixture();
    rebuild();
    syncOccasions(); // the diary follows the day, and drops the old rows first
    emit m_notifier.changed();
    return true;
}

bool DayTripRepository::selectPrevDay()
{
    const QVector<DayIdentityRow> rows = identityDays();
    if (rows.isEmpty())
        return m_fixture->selectPrevDay();
    const int index = indexOfDate(rows, m_selected);
    if (index <= 0)
        return false;
    return selectDate(rows.at(index - 1).date);
}

bool DayTripRepository::selectNextDay()
{
    const QVector<DayIdentityRow> rows = identityDays();
    if (rows.isEmpty())
        return m_fixture->selectNextDay();
    const int index = indexOfDate(rows, m_selected);
    if (index < 0 || index + 1 >= rows.size())
        return false;
    return selectDate(rows.at(index + 1).date);
}

bool DayTripRepository::selectLiveDay()
{
    const QVector<DayIdentityRow> rows = identityDays();
    if (rows.isEmpty())
        return m_fixture->selectLiveDay();
    const QDate live = m_identity->identitySnapshot().liveDate;
    if (m_selected == live)
        return false; // same contract as the fixture: no move, no true
    return selectDate(live);
}

void DayTripRepository::refresh()
{
    m_started = true;
    if (m_identity)
        m_identity->refresh();
}

Source DayTripRepository::source() const
{
    if (identityDays().isEmpty())
        return Source::Fixture;
    return (m_identity && m_identity->identityIsLastGood()) ? Source::LastGood : Source::Live;
}

SyncState DayTripRepository::state() const
{
    return m_identity ? stateOf(m_identity->identityState()) : SyncState::Idle;
}

QDateTime DayTripRepository::asOf() const
{
    return {};
}

RepoError DayTripRepository::lastError() const
{
    if (state() != SyncState::Failed || !m_identity)
        return {};
    RepoError error;
    error.code = m_identity->identityLastError();
    error.subject = QStringLiteral("day-identity");
    return error;
}

bool DayTripRepository::isChecklistMember() const
{
    if (m_packing)
        return m_packing->packCanRead();
    return m_fixture->isChecklistMember();
}

bool DayTripRepository::canEditChecklist() const
{
    // D-1. Two things have to be true, not one: the server says this login may
    // edit the wardrobe, AND this build has somewhere durable to put the write.
    // Brief 10 K3's answer, one screen over - a tap that reaches nothing is
    // worse than a screen that never offered it.
    if (m_packing)
        return m_packing->packCanEdit() && m_writes != nullptr;
    return m_fixture->canEditChecklist();
}

QJsonArray DayTripRepository::packingPlans() const
{
    return m_packing ? m_packing->packPlans() : QJsonArray();
}

QJsonObject DayTripRepository::packingItemStates() const
{
    if (!m_packing)
        return {};
    const QJsonObject states = m_packing->packItemStates();
    if (!m_writes)
        return states;
    // D-1. The server's answer, with whatever this device is still holding for
    // that row laid over it. This is what `m_packPending` used to do inside the
    // channel, done by the queue instead - so it survives a refetch, a restart,
    // and a screen that never asked.
    const QString planId =
        m_packing->selectedPackPlan().value(QStringLiteral("id")).toString();
    if (planId.isEmpty())
        return states;
    const QJsonValue queued = m_writes->pendingValue(QStringLiteral("packing_plans"), planId,
                                                     QStringLiteral("item_states"));
    return queued.isObject() ? queued.toObject() : states;
}

QString DayTripRepository::packState() const
{
    return m_packing ? m_packing->packState() : QStringLiteral("idle");
}

QString DayTripRepository::packingTravelerId() const
{
    return m_packing ? m_packing->packTravelerId() : QString();
}

QString DayTripRepository::packingWriteMessage() const
{
    return m_packWriteMessage;
}

void DayTripRepository::setPackingTravelerId(const QString &travelerId)
{
    if (m_packing)
        m_packing->setPackTravelerId(travelerId);
}

void DayTripRepository::setPacked(const QString &itemId, bool packed)
{
    if (!m_packing || !m_writes)
        return;
    // The states ON SCREEN, so two taps in a row compose rather than the second
    // one deciding against a value the traveler has already changed.
    const QJsonObject next = m_packing->packTapStates(packingItemStates(), itemId, packed);
    if (next.isEmpty())
        return;
    // The whole wire row goes in, so the write cannot state where a field is
    // going and forget where it came from, or which rev it read.
    const QString writeId =
        enqueue(WriteProject::writeFor(QStringLiteral("packing_plans"),
                                       m_packing->selectedPackPlan(),
                                       QStringLiteral("item_states"), next));
    if (writeId.isEmpty()) {
        // The refusal is the queue's - no rev on the row (a server that predates
        // migration 020), no device id, a row whose last write the server held.
        // Whatever it was, the tap did not stick and the traveler is told so.
        m_packWriteMessage = QStringLiteral("That change could not be saved.");
        emit m_notifier.writeRefused(itemId, 0);
        return;
    }
    m_packWriteMessage.clear();
    // I-2. The write is durable now; this is what carries it. A device with no
    // server, no token or no push channel keeps it, and the next refresh that
    // comes back sends it.
    if (m_push)
        m_push->flush();
    emit m_notifier.changed();
}

void DayTripRepository::refreshPack()
{
    if (!m_packing)
        return;
    if (m_identity) {
        const QString tripId = m_identity->identitySnapshot().trip.id;
        if (!tripId.isEmpty())
            m_packing->setTripId(tripId);
    }
    if (m_pull)
        m_pull->pull();
    else
        m_packing->ensurePack();
}

void DayTripRepository::onPackingChanged()
{
    // I-2, the reconnect. The channel just answered, so this device has a
    // server and a token; anything a crossing left waiting goes now. A flush
    // with nothing waiting sends no request at all, so this costs a poll
    // nothing.
    if (m_push)
        m_push->flush();
    emit m_notifier.changed();
}

void DayTripRepository::setWriteQueue(WriteQueue *queue)
{
    m_writes = queue;
}

void DayTripRepository::setWritePull(SyncPullChannel *pull)
{
    m_pull = pull;
}

void DayTripRepository::setWritePush(SyncPushChannel *push)
{
    m_push = push;
    if (!m_push)
        return;
    // The row the tap was decided against is stale the moment the server takes
    // the write: it holds the value that was replaced and a rev the server has
    // bumped. Re-listing is what makes the NEXT tap a merge rather than a
    // conflict, and it is why the tick stays on rather than reverting when the
    // save succeeds.
    m_push->setSettledHook([this](const QString &collection) {
        if (collection == QLatin1String("packing_plans"))
            refreshPack();
    });
}

void DayTripRepository::setNowForTest(const QDateTime &now)
{
    m_nowOverride = now;
}

QString DayTripRepository::enqueue(const FieldWrite &write)
{
    // K3 until a queue is installed: with nowhere durable to put a write,
    // answering with a writeId would name a write that never reached a disk.
    if (!m_writes)
        return {};
    // The stamp is the moment of the edit, which is what section 6.9 shows the
    // other side as `versions[].at`. The server stores it verbatim and parses
    // nothing, so the format is chosen to be read by a person.
    const QDateTime at = m_nowOverride.isValid() ? m_nowOverride
                                                : QDateTime::currentDateTimeUtc();
    return m_writes->enqueue(write, at.toString(Qt::ISODateWithMs));
}

QVector<WriteReceipt> DayTripRepository::pending() const
{
    return m_writes ? m_writes->pending() : QVector<WriteReceipt>{};
}

int DayTripRepository::groupRefreshMs() const
{
    return m_groupRefresh.interval() > 0 ? m_groupRefresh.interval()
                                         : kDefaultGroupRefreshMs;
}

bool DayTripRepository::groupTickIsRunning() const
{
    return m_groupRefresh.isActive();
}

void DayTripRepository::setGroupRefreshMs(int ms)
{
    if (ms <= 0)
        return; // a zero interval is a busy loop, not a faster card
    m_groupRefresh.setInterval(ms);
    if (m_group && m_groupStarted)
        m_groupRefresh.start();
}

/// Brief 14 K11, K15. Absent means there is no group channel at all, which is
/// the rung on which Leave-by may still paint the authored rows. Present is a
/// channel's own answer, including the honest "has not listed yet".
std::optional<GroupFeed> DayTripRepository::groupFeed() const
{
    // A channel pointed at nothing is not a channel that has not answered: it
    // is a build with no server, which is K11's fixture rung. Reporting it the
    // other way would blank the group card on every look-lock plate.
    if (!m_group || !m_group->groupIsConfigured())
        return std::nullopt;
    ensureGroupStarted();
    return m_group->groupFeed();
}

/// K25. The tap goes straight through: the channel owns the actor gate, the id
/// resolution and the pending file, and this class owns only the ids it already
/// holds from Brief 10.
void DayTripRepository::shareCheckin(const QString &status,
                                     std::optional<int> slackMinutes)
{
    if (!m_group) {
        m_shareOutcome = QStringLiteral("off");
        return;
    }
    ensureGroupStarted();
    m_shareOutcome = m_group->shareCheckin(status, slackMinutes.has_value(),
                                           slackMinutes.value_or(0));
    // K6. The tap recorded a pending create; the tick sends it. Waking the
    // channel here would send the FIRST of three taps made with no signal, and
    // the newest one is the one that is still true.
}

QString DayTripRepository::shareOutcome() const
{
    if (!m_group)
        return m_shareOutcome;
    const QString settled = m_group->shareOutcome();
    return settled.isEmpty() ? m_shareOutcome : settled;
}

void DayTripRepository::ensureGroupStarted() const
{
    if (!m_group)
        return;
    // K25's first leg. The Brief 10 snapshot already holds the day, the trip
    // and the scope, so the channel is handed them rather than looking them up
    // through a date filter that carries no trip clause.
    m_group->setGroupIds(m_identity->identitySnapshot().trip.id,
                         m_hasDay ? m_day.id : QString(),
                         m_hasDay ? m_day.scope : QString());
    m_group->setGroupDate(m_hasDay ? m_day.date : QDate());
    // K16. The clock starts only when a tick would actually do something: a
    // look-lock box with no TP_URL, and a login the gate turned down, both
    // leave it stopped rather than running against nothing.
    if (!m_groupStarted && m_group->groupCanRun()) {
        m_groupStarted = true;
        m_groupRefresh.start();
    }
    m_group->ensureGroup();
}

/// K16. One signal reaches the ViewModel whatever moved the card - the first
/// list, the 15 s re-list, or a tap settling. A login the gate turned down
/// stops the clock here rather than probing again four times a minute.
void DayTripRepository::onGroupChanged()
{
    if (!m_group->groupCanRun()) {
        m_groupRefresh.stop();
        m_groupStarted = false;
    }
    emit m_notifier.changed();
}

void DayTripRepository::ensureStarted() const
{
    if (m_started)
        return;
    m_started = true;
    m_identity->ensureIdentity();
    syncOccasions();
}

void DayTripRepository::onIdentityChanged()
{
    rebuild(); // K15: keeps the selected date when the new list still has it
    if (!identityDays().isEmpty())
        syncFixture();
    // Brief 11 K23: a new calendar is a new prefetch list. The live days may
    // have just replaced the fixture's, and those are the dates worth storing.
    m_occasionsPrefetched = false;
    syncOccasions(); // the visible day may have just acquired its id
    emit m_notifier.changed();
}

/// Brief 11 K24: one signal reaches the ViewModel, whatever moved the diary -
/// the first list, the 60 s re-list, or a day flip. paintDiary() runs on it.
void DayTripRepository::onOccasionsChanged()
{
    prefetchOtherDays();
    emit m_notifier.changed();
}

void DayTripRepository::prefetchOtherDays()
{
    if (!m_occasions || m_occasionsPrefetched)
        return;
    const QString state = m_occasions->occasionState();
    if (state != QStringLiteral("ready") && state != QStringLiteral("empty"))
        return; // K23: the walk starts only once the visible day has an answer
    m_occasionsPrefetched = true;
    int budget = kPrefetchDayCap;
    for (const DayRow &row : days()) {
        if (row.date == m_day.date)
            continue; // ensureOccasions already owns the visible day
        if (budget == 0)
            break;
        --budget;
        // The channel drops a day with no id and one already listed, so this
        // walk states the policy and nothing else (K8).
        m_occasions->prefetchOccasions(row.date, row.id);
    }
}

void DayTripRepository::syncOccasions() const
{
    if (!m_occasions)
        return;
    // K8: the day id comes from the repository's own visible day. There is no
    // by-date lookup to fall back to, so no id means no request.
    // K10: the day's all_aboard travels with the day id, because the diary
    // cannot tell the return-to-ship row from the ashore row without it.
    m_occasions->setOccasionDay(m_hasDay ? m_day.date : QDate(),
                                m_hasDay ? m_day.id : QString(),
                                m_hasDay ? m_dayAllAboard : QString());
    m_occasions->ensureOccasions();
}

void DayTripRepository::syncFixture()
{
    m_fixtureInSync = m_fixture->selectDate(m_selected);
}

void DayTripRepository::rebuild()
{
    m_snapshot = m_fixture->snapshot();
    const QVector<DayIdentityRow> rows = identityDays();
    if (rows.isEmpty()) {
        const DayRow *day = m_fixture->visibleDay();
        m_hasDay = day != nullptr;
        if (m_hasDay)
            m_day = *day;
        // The fixture has no identity row to read all_aboard from, and its own
        // diary rows carry `critical` as JSON, so the live rule stays quiet.
        m_dayAllAboard.clear();
        return;
    }
    int index = indexOfDate(rows, m_selected);
    if (index < 0)
        index = indexOfDate(rows, m_identity->identitySnapshot().liveDate);
    if (index < 0)
        index = 0; // K8 last leg: the first day in the active list
    m_selected = rows.at(index).date;
    m_day = rowFrom(rows.at(index));
    m_dayAllAboard = rows.at(index).allAboardHhmm;
    m_hasDay = true;
    m_snapshot.canGoPrev = index > 0;
    m_snapshot.canGoNext = index + 1 < rows.size();
    m_snapshot.isLiveDay = m_selected == m_identity->identitySnapshot().liveDate;

    // The trip-level chrome the journal line paints. The ViewModel reads one
    // answer and never asks which source produced it: the span comes from
    // trips.start/end, and the fixture banner is empty because these rows are
    // not the design fixture.
    //
    // K-12: the vehicle name is the SELECTED DAY's, not the trip's. Migration
    // 021 moved it to segments.vehicle_name, and a trip that sails and then
    // flies home names two vehicles - `trips.ship` could only ever say one of
    // them, and after 021 it says nothing at all. `shipShortName` keeps its
    // name here because that is the fixture key and the FrameChrome input, and
    // renaming it would force a look-lock re-capture for no painted change.
    const DayIdentityTrip trip = m_identity->identitySnapshot().trip;
    m_snapshot.visible.date = m_day.date;
    m_snapshot.visible.dayKind = m_day.kind;
    m_snapshot.visible.portTitle = m_day.portTitle;
    m_snapshot.visible.dayNumber = m_day.dayNumber;
    m_snapshot.visible.shipShortName = rows.at(index).vehicleName;
    if (m_snapshot.visible.shipShortName.isEmpty() && m_fixture)
        m_snapshot.visible.shipShortName = m_fixture->snapshot().visible.shipShortName;
    m_snapshot.visible.dayCount = trip.dayCount;
    m_snapshot.visible.liveDate = m_identity->identitySnapshot().liveDate;
    m_snapshot.visible.label.clear(); // K10
}
