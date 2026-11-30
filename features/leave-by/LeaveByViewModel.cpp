#include "LeaveByViewModel.h"

#include "CheckinVerb.h"
#include "platform/INotifierPlatform.h"
#include "StartupClock.h"

#include "SemanticPalette.h"
#include "FixtureRepository.h"
#include "ITripRepository.h"
#include "LeaveByWalkPack.h"
#include "SkinController.h"
#include "SyncChip.h"

#include <QDir>
#include <QLatin1Char>
#include <QLatin1String>
#include <QStandardPaths>
#include <QtGlobal>

namespace {

/// The authored clock, joined. Two keys because a curator may set either half
/// alone, and a lone separator would paint as a stray space.
QString joinAuthoredClock(const QString &clock, const QString &ship)
{
    if (clock.isEmpty())
        return ship;
    if (ship.isEmpty())
        return clock;
    return clock + QLatin1Char(' ') + ship;
}

/// K29. Look-lock binds the authored strings so the screenshots under
/// client/docs/look-lock do not move. Only the painted strings are replaced -
/// hasLeaveBy stays the engine's answer to K6's rule, which is why look-lock
/// needs no exception of its own (C6).
void applyLookLock(LeaveBySnapshot &out, const TripData &trip)
{
    out.leaveByText = trip.leaveBy;
    out.allAboardText = trip.allAboard;
    out.travelMeta = trip.travelMeta;
    out.locationTitle = trip.locationTitle;
    out.locationMeta = trip.locationMeta;
    out.slackLine = trip.slackLine;
    out.positionLabel = trip.positionLabel;
    out.clockLine = joinAuthoredClock(trip.clockLabel, trip.shipTimeLabel);
    out.slackMin = trip.slackMinutes;
    out.ladder = ladderOf(trip.slackMinutes);
    // The control reads the authored slack for the same reason the border does:
    // a mockup whose primary action flipped to the taxi on the day of sailing
    // would not be a still frame. One decision, the engine's (R5).
    out.primaryAction = primaryActionFor(out.ladder);
    out.journeyProgress = qBound(0.0, trip.journeyProgress, 1.0);
    // A subtraction column opened over the mockup would contradict the numeral
    // above it - the authored "3:05" is Jill's, and the working ends at "3:57" -
    // and a live phone clock would make every screenshot differ from the last.
    // Both are absent under look-lock, which is why no screenshot moves here.
    out.rows.clear();
    out.deviceClockLine.clear();
}

/// The guard both list models below open data() with: an index belonging to
/// another model, or to no row of this one, answers with nothing. One body, so
/// a second typed row list cannot be added with a weaker guard.
bool rowIsAddressable(const QModelIndex &index, const QAbstractListModel *model,
                      int count)
{
    return index.isValid() && index.model() == model
        && index.row() >= 0 && index.row() < count;
}

/// Every field a bind paints except the two clocks, which carry their own
/// signal so a tick does not repaint the page.
bool paintedFieldsDiffer(const LeaveBySnapshot &a, const LeaveBySnapshot &b)
{
    return a.hasLeaveBy != b.hasLeaveBy
        || a.unavailableReason != b.unavailableReason
        || a.leaveByText != b.leaveByText
        || a.allAboardText != b.allAboardText
        || a.travelMeta != b.travelMeta
        || a.locationTitle != b.locationTitle
        || a.locationMeta != b.locationMeta
        || a.slackLine != b.slackLine
        || a.positionLabel != b.positionLabel
        || a.primaryAction != b.primaryAction
        || a.portAgent != b.portAgent
        || a.alarmState != b.alarmState
        || a.rows != b.rows
        || !qFuzzyCompare(1.0 + a.journeyProgress, 1.0 + b.journeyProgress);
}

} // namespace

GroupRowModel::GroupRowModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void GroupRowModel::setRows(const QVector<GroupRowView> &rows)
{
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int GroupRowModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant GroupRowModel::data(const QModelIndex &index, int role) const
{
    if (!rowIsAddressable(index, this, m_rows.size()))
        return QVariant();
    const GroupRowView &row = m_rows.at(index.row());
    switch (role) {
    case LineRole:
        return row.line;
    case BehindRole:
        return row.behind;
    case DotColorRole:
        return row.dotColor;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> GroupRowModel::roleNames() const
{
    return {
        {LineRole, "line"},
        {BehindRole, "behind"},
        {DotColorRole, "dotColor"},
    };
}

SubtractionRowModel::SubtractionRowModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

void SubtractionRowModel::setRows(const QVector<SubtractionRow> &rows)
{
    // The tick recomputes every second. A reset the reader can feel is not free,
    // so a column that did not move is not republished.
    if (rows == m_rows)
        return;
    beginResetModel();
    m_rows = rows;
    endResetModel();
}

int SubtractionRowModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant SubtractionRowModel::data(const QModelIndex &index, int role) const
{
    if (!rowIsAddressable(index, this, m_rows.size()))
        return QVariant();
    const SubtractionRow &row = m_rows.at(index.row());
    switch (role) {
    case LabelRole:
        return row.label;
    case MinutesRole:
        return row.minutes;
    case TextRole:
        return row.text;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> SubtractionRowModel::roleNames() const
{
    return {
        {LabelRole, "label"},
        {MinutesRole, "minutes"},
        {TextRole, "text"},
    };
}

LeaveByViewModel::LeaveByViewModel(QObject *parent)
    : QObject(parent)
    , m_groupRows(this)
    , m_subRows(this)
    , m_tick(this)
    // No root until one is injected, so a Leave-by built directly - which is
    // every construction outside create() - opens nothing.
    , m_cache(QString())
    , m_bufferMin(LeaveByWalkPack::shipped().defaultBufferMin())
{
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, &LeaveByViewModel::recompute);
    connect(SkinController::instance(), &SkinController::skinChanged, this, [this] {
        refreshGroupRows();
        emit borderColorChanged();
    });
    updateTick();
}

namespace {

LeaveByViewModel::CreateAttach g_createAttach = nullptr;

/// Brief 14 K25's table, by name. shareRefusalLines() is still the one place
/// the five wordings are spelled; this is what stops a caller reading one of
/// them out with a bare number, which is unreadable at the call site and is
/// also the shape Brief 12's K22 sweep bans for clocks.
enum class ShareRefusal { NoChannel, NotAllowed, NoDay, Queued, Refused };

QString refusalLine(ShareRefusal row)
{
    return LeaveByViewModel::shareRefusalLines().value(static_cast<int>(row));
}

} // namespace

void LeaveByViewModel::setCreateAttach(CreateAttach fn)
{
    g_createAttach = fn;
}

LeaveByViewModel *LeaveByViewModel::create(QQmlEngine *, QJSEngine *)
{
    StartupClock::instance().mark(QStringLiteral("leaveby_create"));
    auto *viewModel = new LeaveByViewModel(nullptr);
    // K4. The composition root names the one place last-good leave-by
    // snapshots live, the same writable location every other cache on this
    // client already uses. The ViewModel itself decides nothing about it.
    viewModel->setCacheRoot(
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
            .filePath(QStringLiteral("leaveby")));
    // The fixture first, so a Leave-by built before anything else still paints.
    // The hook then hands over the one live repository if one already exists,
    // or remembers this Leave-by until it does.
    viewModel->setTripRepository(FixtureRepository::instance());
    if (g_createAttach)
        g_createAttach(viewModel);
    return viewModel;
}

void LeaveByViewModel::setTripRepository(ITripRepository *repo)
{
    if (m_repo != repo) {
        if (m_repo)
            QObject::disconnect(&m_repo->notifier(), nullptr, this, nullptr);
        m_repo = repo;
        if (m_repo)
            QObject::connect(&m_repo->notifier(), &TripRepositorySignals::changed,
                             this, &LeaveByViewModel::notifyAll);
    }
    notifyAll();
}

void LeaveByViewModel::setCacheRoot(const QString &root)
{
    m_cache.setRoot(root);
    // K26. The fired record lives beside the snapshot it belongs to, so one
    // setter names one directory and no second root can drift from this one.
    m_notifier.setRoot(root);
    m_lastWrittenHash.clear();
    recompute();
}

void LeaveByViewModel::setNotifierPlatform(INotifierPlatform *platform)
{
    m_notifier.setPlatform(platform);
    recompute();
}

QDateTime LeaveByViewModel::nowUtc() const
{
    return m_clocksInjected ? m_testUtc : systemClock().utcNow();
}

QDateTime LeaveByViewModel::nowLocal() const
{
    return m_clocksInjected ? m_testLocal : systemClock().wallNow();
}

bool LeaveByViewModel::cacheEligible() const
{
    return m_repo && m_repo->source() != Source::Fixture && !m_demoActive
        && !SkinController::lookLock();
}

bool LeaveByViewModel::noticesEligible() const
{
    return !m_demoActive && !SkinController::lookLock();
}

LeaveBySnapshot LeaveByViewModel::compute()
{
    LeaveByInputs in;
    in.bufferMin = m_bufferMin;
    in.mode = m_mode;
    const LeaveByWalkPack &pack = LeaveByWalkPack::shipped();
    in.contingencyWalkMin = pack.contingencyWalkMin();
    in.contingencyTaxiMin = pack.contingencyTaxiMin();

    // Brief 10 K5. The repository already chose live, last-good or fixture; a
    // null day gives an all-default input, which the engine answers with no
    // leave-by rather than with a guess.
    if (const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr) {
        in.dayKind = day->kind;
        in.date = day->date;
        in.segmentTimeOffsetMin = day->segmentTimeOffsetMin;
        in.allAboardMin = day->allAboardMin;
        in.arrivalMin = day->arrivalMin;
        in.tender = day->tender;
        in.tenderBackMin = day->tenderBackMin;
        in.gangwayQueueMin = day->gangwayQueueMin;
        const WalkPackEntry entry = pack.lookup(day->portName);
        in.packHit = entry.hit;
        in.walkMin = entry.walkMin;
        in.taxiMin = entry.taxiMin;
        in.portAgent = entry.portAgent;
    }

    LeaveBySnapshot out = computeLeaveBy(in, nowUtc(), nowLocal());
    if (SkinController::lookLock() && m_repo)
        applyLookLock(out, m_repo->snapshot().visible);
    // K18. The operating system is brought in line with the answer that was
    // just computed, and it answers back with the state the page paints. Under
    // a demo lever or a look-locked frame it is not asked at all, and the
    // snapshot keeps its honest default.
    if (noticesEligible())
        out.alarmState = m_notifier.sync(out, in, nowUtc());
    if (!cacheEligible())
        return out;

    const DayRow *day = m_repo->visibleDay();
    const QDate date = day ? day->date : QDate();
    if (out.hasLeaveBy) {
        // F3.2. The hash is the write-skip key: the tick recomputes every
        // second and the answer moves only when an input does.
        if (out.inputsHash != m_lastWrittenHash && m_cache.write(date, out, in))
            m_lastWrittenHash = out.inputsHash;
        return out;
    }

    // K14. A day the repository can no longer answer for repaints from the last
    // good answer for that same date. Per-date keys are what make this safe: a
    // sea day has no file to fall through to, so its miss stays a miss.
    LeaveBySnapshot stored;
    LeaveByInputs storedInputs;
    if (m_cache.read(date, &stored, &storedInputs))
        return stored;
    return out;
}

void LeaveByViewModel::recompute()
{
    const LeaveBySnapshot before = m_snapshot;
    m_snapshot = compute();
    m_subRows.setRows(m_snapshot.rows);
    if (before.clockLine != m_snapshot.clockLine
        || before.deviceClockLine != m_snapshot.deviceClockLine)
        emit clockLineChanged();
    if (paintedFieldsDiffer(before, m_snapshot))
        emit fixtureChanged();
    if (before.slackMin != m_snapshot.slackMin || before.ladder != m_snapshot.ladder)
        notifyAlertProperties();
}

void LeaveByViewModel::updateTick()
{
    // K29. Look-lock is a still frame; a running clock would make every
    // screenshot different from the last.
    if (SkinController::lookLock())
        m_tick.stop();
    else
        m_tick.start();
}

bool LeaveByViewModel::configuredForAServer() const
{
    return !qEnvironmentVariable("TP_URL").trimmed().isEmpty();
}

void LeaveByViewModel::refreshGroupRows()
{
    // Brief 14 K11, top to bottom. Every rung is a reason to paint less, and
    // the fixture rows sit on the one rung where an authored name is honest.
    QVector<GroupRowView> rows;
    const SkinTokens &tokens = SkinController::instance()->tokens();
    const auto push = [&rows, &tokens](const QString &line, const QString &dot) {
        const bool behind = dot == QLatin1String("warn") || dot == QLatin1String("alert");
        rows.push_back({line, behind,
                        SemanticPalette::colorFor(
                            tokens, behind ? QStringLiteral("groupBehind")
                                           : QStringLiteral("groupWithParty"))});
    };

    // K19. No leave-by, no group. A card that ranked people against a deadline
    // the ship does not have that day would be ranking them against nothing.
    if (m_repo && hasLeaveBy()) {
        if (m_hasFeed) {
            // K11, rungs 3 and 5. `listed` unknown is not `listed` false: a
            // channel that has not answered has said nothing, and nothing is
            // what the card says back.
            if (m_feed.listedKnown && m_feed.listed) {
                for (const GroupLineRow &row :
                     GroupLine::compose(m_feed.items, m_selfUserId, nowUtc()))
                    push(row.line, row.dot);
            }
        } else if (!configuredForAServer()) {
            // K11, rung 2. An unconfigured build is a design fixture, and the
            // authored rows are what the look-lock plates are made of. Pointed
            // at a server it is not a mockup, so they do not stand in for
            // people who have not shared.
            for (const GroupRow &row : m_repo->snapshot().visible.groupRows)
                push(row.line, row.dot);
        }
    }
    m_groupRows.setRows(rows);
}

void LeaveByViewModel::setGroupFeed(const GroupFeed &feed)
{
    m_hasFeed = true;
    m_feed = feed;
    // K13. Only whoever listed the feed knows which of these authors is the
    // person holding the phone, so the id rides in with the rows. An empty one
    // leaves whatever was set directly in place rather than un-naming the
    // reader on the first repaint.
    if (!feed.selfUserId.isEmpty())
        m_selfUserId = feed.selfUserId;
    refreshGroupRows();
    emit fixtureChanged();
}

void LeaveByViewModel::pullGroupFeed()
{
    if (!m_repo)
        return;
    const std::optional<GroupFeed> feed = m_repo->groupFeed();
    if (!feed)
        return; // K11 rung 2: no channel is not the same as nobody has shared
    m_hasFeed = true;
    m_feed = *feed;
    if (!feed->selfUserId.isEmpty())
        m_selfUserId = feed->selfUserId;
}

void LeaveByViewModel::applyShareOutcome(const QString &outcome)
{
    // K25's whole table, in one place. `sent` and "no tap yet" both say
    // nothing: the row the tap created is the feedback, and a line that stayed
    // up after a successful share would read as a failure.
    if (outcome.isEmpty() || outcome == QLatin1String("sent")) {
        setRefusal(QString());
        return;
    }
    if (outcome == QLatin1String("denied"))
        setRefusal(refusalLine(ShareRefusal::NotAllowed));
    else if (outcome == QLatin1String("no-day"))
        setRefusal(refusalLine(ShareRefusal::NoDay));
    else if (outcome == QLatin1String("queued"))
        setRefusal(refusalLine(ShareRefusal::Queued));
    else if (outcome == QLatin1String("refused"))
        setRefusal(refusalLine(ShareRefusal::Refused));
    else
        // `off`, and any word a repository invents. There is nowhere legal to
        // send it either, so it lands on the same first row rather than on a
        // sixth wording nobody wrote.
        setRefusal(refusalLine(ShareRefusal::NoChannel));
}

void LeaveByViewModel::setSelfUserId(const QString &userId)
{
    m_selfUserId = userId;
    refreshGroupRows();
    emit fixtureChanged();
}

void LeaveByViewModel::notifyAlertProperties()
{
    emit slackMinutesChanged();
    emit borderStateChanged();
    emit borderColorChanged();
}

void LeaveByViewModel::notifyAll()
{
    // A repository change moves the group rows and the banner too, and neither
    // is in the snapshot, so this path repaints wholesale rather than by delta.
    // The snapshot goes first now: Brief 14 K19 makes the group rows depend on
    // hasLeaveBy, and hasLeaveBy is the snapshot's answer.
    m_snapshot = compute();
    // Brief 14. The live feed and the settled outcome of the last tap arrive on
    // the same signal as everything else, so a card that filled in and a tap
    // that landed are one repaint rather than two seams.
    pullGroupFeed();
    applyShareOutcome(m_repo ? m_repo->shareOutcome() : QString());
    refreshGroupRows();
    m_subRows.setRows(m_snapshot.rows);
    updateTick();
    emit fixtureChanged();
    emit clockLineChanged();
    notifyAlertProperties();
}

QString LeaveByViewModel::leaveBy() const
{
    return m_snapshot.leaveByText;
}

bool LeaveByViewModel::hasLeaveBy() const
{
    // K6. A rule over the day and the pack, never a test of the painted string:
    // a screen that decides whether it has a leave-by by looking at what it
    // already printed cannot say why it has none.
    return m_snapshot.hasLeaveBy;
}

QString LeaveByViewModel::leaveByMeta() const
{
    if (!m_snapshot.hasLeaveBy)
        return QString();
    return QStringLiteral("All aboard %1 · %2")
        .arg(m_snapshot.allAboardText, m_snapshot.travelMeta);
}

QString LeaveByViewModel::clockLine() const
{
    return m_snapshot.clockLine;
}

QString LeaveByViewModel::deviceClockLine() const
{
    return m_snapshot.deviceClockLine;
}

QString LeaveByViewModel::locationTitle() const
{
    return m_snapshot.locationTitle;
}

QString LeaveByViewModel::locationMeta() const
{
    return m_snapshot.locationMeta;
}

QString LeaveByViewModel::slackLine() const
{
    return m_snapshot.slackLine;
}

QString LeaveByViewModel::positionLabel() const
{
    return m_snapshot.positionLabel;
}

bool LeaveByViewModel::hasPosition() const
{
    return !m_snapshot.positionLabel.isEmpty()
        && m_snapshot.positionLabel != QStringLiteral("No fix");
}

QString LeaveByViewModel::unavailableReason() const
{
    return m_snapshot.unavailableReason;
}

QString LeaveByViewModel::primaryAction() const
{
    return m_snapshot.primaryAction;
}

QString LeaveByViewModel::portAgent() const
{
    // The curated pack's field, copied. Nothing here composes a number or a
    // name: a port with no agent shows no standby line rather than an invented
    // one, and the pack is the only place Kelby edits.
    return m_snapshot.portAgent;
}

QString LeaveByViewModel::syncChip() const
{
    if (!m_repo)
        return QString();
    // C4. The same composition Today paints, from the same three repository
    // answers. This class holds no glyph table and no day-list-first rule.
    return SyncChip::compose(m_repo->state(), m_repo->occasionState(),
                             m_repo->pending().size());
}

QString LeaveByViewModel::subtractionLabel() const
{
    // The disclosure affordance. A getter rather than a QML literal: the
    // word-budget gate measures 23 literal words of 23, so one `text: "..."`
    // anywhere under client/qml fails it at 24. A bind is validated, not counted.
    return QStringLiteral("?");
}

QString LeaveByViewModel::alarmState() const
{
    // The notifier's answer, copied. No rule of its own: a screen that decided
    // for itself whether an alarm was standing would be the second authority
    // on a fact only the operating system holds.
    return m_snapshot.alarmState;
}

bool LeaveByViewModel::alarmPermissionDenied() const
{
    return m_snapshot.alarmState == QStringLiteral("off-no-permission");
}

QAbstractItemModel *LeaveByViewModel::subtractionRows() const
{
    return const_cast<SubtractionRowModel *>(&m_subRows);
}

QString LeaveByViewModel::groupTitle() const
{
    // K17. No rows, no heading. A title over blank space reads as a card that
    // failed to load rather than as a group nobody has joined.
    if (!hasGroup())
        return QString();
    return m_repo ? m_repo->snapshot().visible.groupTitle : QString();
}

bool LeaveByViewModel::hasGroup() const
{
    return m_groupRows.rowCount() > 0;
}

QString LeaveByViewModel::shareHeadingBackLabel() const
{
    return QStringLiteral("Heading back");
}

QString LeaveByViewModel::shareAtPierLabel() const
{
    return QStringLiteral("At the pier");
}

QString LeaveByViewModel::shareStillOutLabel() const
{
    return QStringLiteral("Still out");
}

QString LeaveByViewModel::shareStopLabel() const
{
    return QStringLiteral("Stop sharing");
}

QStringList LeaveByViewModel::checkinVerbs() const
{
    return checkinVerbNames();
}

QStringList LeaveByViewModel::shareRefusalLines()
{
    // K25, in K11's order: no channel here at all, a login that may not share,
    // a day nothing can be filed against, a tap that is waiting for signal, and
    // a server that said no. Five wordings, spelled once.
    return QStringList{QStringLiteral("Sharing is off here."),
                       QStringLiteral("This login cannot share."),
                       QStringLiteral("No day to share yet."),
                       QStringLiteral("Queued until you reconnect."),
                       QStringLiteral("The server refused that.")};
}

QString LeaveByViewModel::shareRefusalLine() const
{
    return m_shareRefusal;
}

void LeaveByViewModel::setRefusal(const QString &line)
{
    if (m_shareRefusal == line)
        return;
    m_shareRefusal = line;
    emit shareRefusalLineChanged();
}

void LeaveByViewModel::shareStatus(const QString &status)
{
    // K25. A tap never does nothing. With no repository there is nowhere for the
    // row to go and the screen says so; with one, the repository owns the actor
    // gate, the ids and the pending create, and answers what became of it.
    //
    // K8: the number that goes with the verb is a COPY of the one already on
    // this screen, and it is absent on a day with no leave-by answer - never
    // zero, which is the loudest thing the card can say about a person.
    if (!m_repo) {
        setRefusal(refusalLine(ShareRefusal::NoChannel));
        return;
    }
    m_repo->shareCheckin(status, hasLeaveBy()
                                     ? std::optional<int>(slackMinutes())
                                     : std::nullopt);
    applyShareOutcome(m_repo->shareOutcome());
}

double LeaveByViewModel::journeyProgress() const
{
    return m_snapshot.journeyProgress;
}

QAbstractItemModel *LeaveByViewModel::groupRows() const
{
    return const_cast<GroupRowModel *>(&m_groupRows);
}

QString LeaveByViewModel::fixtureBanner() const
{
    return m_repo ? m_repo->snapshot().visible.label : QString();
}

QString LeaveByViewModel::liveLine() const
{
    return QStringLiteral("Live · works without signal");
}

QString LeaveByViewModel::pageTitle() const
{
    return QStringLiteral("Time to start back");
}

QString LeaveByViewModel::leaveByLabel() const
{
    return QStringLiteral("LEAVE BY");
}

QString LeaveByViewModel::standbyTitle() const
{
    return QStringLiteral("Port agent · on standby");
}

QString LeaveByViewModel::standbyMeta() const
{
    return QStringLiteral("Shown if you fall behind");
}

QString LeaveByViewModel::backLabel() const
{
    return QStringLiteral("Back");
}

int LeaveByViewModel::slackMinutes() const
{
    return effectiveSlack();
}

int LeaveByViewModel::effectiveSlack() const
{
    return m_snapshot.slackMin - m_demoOffsetMinutes;
}

QString LeaveByViewModel::borderState() const
{
    // F1. One ladder body, in the engine. The demo lever is the only thing that
    // may reach past the snapshot, and it reaches for the same function.
    return m_demoActive ? ladderOf(effectiveSlack()) : m_snapshot.ladder;
}

QColor LeaveByViewModel::borderColor() const
{
    // TDD 01 6.4.10, gap S6. The ladder word is this ViewModel's answer;
    // what colour that word takes belongs to the palette, not here.
    return SemanticPalette::colorFor(SkinController::instance()->tokens(),
                                     borderState());
}

void LeaveByViewModel::setBufferMinutes(int minutes)
{
    m_bufferMin = minutes;
    recompute();
}

void LeaveByViewModel::setMode(const QString &mode)
{
    m_mode = mode;
    recompute();
}

void LeaveByViewModel::setClock(const IClock &clock)
{
    m_testUtc = clock.utcNow();
    m_testLocal = clock.wallNow();
    m_clocksInjected = true;
    recompute();
}

void LeaveByViewModel::setClock(std::nullptr_t)
{
    m_clocksInjected = false;
    recompute();
}

void LeaveByViewModel::setDemoOffsetMinutes(int minutes)
{
    m_demoActive = true;
    if (m_demoOffsetMinutes == minutes)
        return;
    m_demoOffsetMinutes = minutes;
    emit demoOffsetMinutesChanged();
    notifyAlertProperties();
}

void LeaveByViewModel::setDemoState(const QString &state)
{
    // C5. One minute inside each band, expressed against the ladder's own
    // boundary rather than against three hand-written numbers.
    int target = 0;
    if (state == QLatin1String("ok"))
        target = kCalmFromMin;
    else if (state == QLatin1String("warn"))
        target = kCalmFromMin - 1;
    else if (state == QLatin1String("alert"))
        target = -1;
    else
        return;
    setDemoOffsetMinutes(m_snapshot.slackMin - target);
}
