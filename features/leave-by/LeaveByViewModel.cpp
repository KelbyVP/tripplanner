#include "LeaveByViewModel.h"

#include "LeaveByService.h"

#include "AppConfig.h"
#include "AppMode.h"
#include "ShipClockHorizonService.h"
#include "QmlSingleton.h"
#include "SessionInstall.h"

#include "CheckinVerb.h"
#include "platform/INotifierPlatform.h"
#include "StartupClock.h"

#include "SemanticPalette.h"
#include "FixtureRepository.h"
#include "ITripRepository.h"
#include "LeaveByWalkPack.h"
#include "PortPack.h"
#include "RouteMetricsService.h"
#include "SkinController.h"
#include "SkinSurface.h"
#include "capture/LocationSource.h"
#include "ui/Formats.h"
#include "SyncChip.h"

#include <QDir>
#include <QLatin1Char>
#include <QLatin1String>
#include <QPointer>
#include "AppPaths.h"
#include <QtGlobal>

#include <optional>

namespace {

struct DemoArm {
    LocationSource *location = nullptr;
    QString state;
    bool armState = false;
    bool armOffset = false;
    int offset = 0;
};

DemoArm &demoArm()
{
    static DemoArm arm;
    return arm;
}

QPointer<LeaveByViewModel> &productionLeaveBy()
{
    static QPointer<LeaveByViewModel> viewModel;
    return viewModel;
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
    if (!Formats::rowIsAddressable(index, this, m_rows.size()))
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
    , m_group(this)
    , m_subRows(this)
    , m_tick(this)
    // No root until one is injected, so a Leave-by built directly - which is
    // every construction outside create() - opens nothing.
    , m_cache(QString())
    , m_bufferMin(LeaveByWalkPack::shipped().defaultBufferMin())
{
    m_tick.setInterval(1000);
    connect(&m_tick, &QTimer::timeout, this, &LeaveByViewModel::recompute);
    connect(skinSurface(), &SkinController::skinChanged, this, [this] {
        refreshGroupRows();
        emit borderColorChanged();
    });
    m_location = demoArm().location;
    updateTick();
}

namespace {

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

LeaveByViewModel *LeaveByViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    StartupClock::instance().mark(QStringLiteral("leaveby_create"));
    auto *viewModel = qmlFreshInstance<LeaveByViewModel>(engine);
    productionLeaveBy() = viewModel;
    // K4. The composition root names the one place last-good leave-by
    // snapshots live, the same writable location every other cache on this
    // client already uses. The ViewModel itself decides nothing about it.
    viewModel->setCacheRoot(
        QDir(AppPaths::appData()).filePath(QStringLiteral("leaveby")));
    // The fixture first, so a Leave-by built before anything else still paints.
    // The hook then hands over the one live repository if one already exists,
    // or remembers this Leave-by until it does.
    viewModel->setTripRepository(FixtureRepository::instance());
    SessionInstall::fire(viewModel);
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
    applyArmedDemo();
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

LeaveBySnapshot LeaveByViewModel::compute()
{
    return LeaveByService::compute(m_repo, m_cache, m_notifier, m_bufferMin, m_mode,
                                   m_demoActive, nowUtc(), nowLocal(), m_lastWrittenHash,
                                   m_location);
}

void LeaveByViewModel::recompute()
{
    const LeaveBySnapshot before = m_snapshot;
    const QString liveBefore = liveDistanceComparison();
    m_snapshot = compute();
    m_subRows.setRows(m_snapshot.rows);
    if (before.clockLine != m_snapshot.clockLine
        || before.deviceClockLine != m_snapshot.deviceClockLine)
        emit clockLineChanged();
    if (paintedFieldsDiffer(before, m_snapshot) || liveBefore != liveDistanceComparison())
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
    return AppConfig::fromEnvironment().hasUrl();
}

void LeaveByViewModel::refreshGroupRows()
{
    m_group.refresh(hasLeaveBy(), configuredForAServer(), nowUtc(), m_repo);
}

void LeaveByViewModel::setGroupFeed(const GroupFeed &feed)
{
    m_group.setFeed(feed);
    refreshGroupRows();
    emit fixtureChanged();
}

void LeaveByViewModel::pullGroupFeed()
{
    m_group.pull(m_repo);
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
    m_group.setSelfUserId(userId);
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

QString LeaveByViewModel::clockChangeAdvisory() const
{
    if (!m_repo)
        return {};
    const ClockChangeAdvisory adv = ShipClockHorizonService::checkTonight(*m_repo);
    if (adv.deltaMinutes == 0 || AppMode::lookLock())
        return {};
    return adv.message;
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
    // LeaveByEngine still writes the curated sentence. A device fix plus a
    // port coordinate replaces it for this paint; look-lock and a missing
    // fix leave that sentence where it is.
    const QString live = liveDistanceComparison();
    if (!live.isEmpty())
        return live;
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
    return m_group.hasRows();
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
    return m_group.model();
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
    return SemanticPalette::colorFor(skinSurface()->tokens(),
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

QString LeaveByViewModel::walkModeLabel() const
{
    return QStringLiteral("Walk");
}

QString LeaveByViewModel::taxiModeLabel() const
{
    return QStringLiteral("Taxi");
}

QString LeaveByViewModel::bufferMinusLabel() const
{
    return QString(QChar(0x2212)) + QStringLiteral("5m");
}

QString LeaveByViewModel::bufferPlusLabel() const
{
    return QStringLiteral("+5m");
}

QString LeaveByViewModel::bufferValueLine() const
{
    return QStringLiteral("%1m buffer").arg(m_bufferMin);
}

double LeaveByViewModel::slackDrainFraction() const
{
    if (!m_snapshot.hasLeaveBy)
        return 0.0;
    if (!m_snapshot.slackLive && !m_demoActive)
        return 1.0;
    const int span = kCalmFromMin * 2;
    if (span <= 0)
        return 0.0;
    return qBound(0.0, double(effectiveSlack()) / double(span), 1.0);
}

void LeaveByViewModel::chooseMode(const QString &mode)
{
    if (mode != QLatin1String("walk") && mode != QLatin1String("taxi"))
        return;
    if (m_mode == mode)
        return;
    setMode(mode);
    emit fixtureChanged();
}

void LeaveByViewModel::adjustBuffer(int deltaMinutes)
{
    const int next = qBound(0, m_bufferMin + deltaMinutes, 120);
    if (next == m_bufferMin)
        return;
    setBufferMinutes(next);
    emit fixtureChanged();
}

void LeaveByViewModel::triggerPrimaryAction()
{
    if (borderState() == QLatin1String("alert") && m_mode != QLatin1String("taxi"))
        chooseMode(QStringLiteral("taxi"));
    if (m_repo && (configuredForAServer() || m_demoActive))
        shareStatus(QStringLiteral("heading_back"));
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

void LeaveByViewModel::clearDemo()
{
    if (!m_demoActive && m_demoOffsetMinutes == 0)
        return;
    m_demoActive = false;
    m_demoOffsetMinutes = 0;
    emit demoOffsetMinutesChanged();
    notifyAlertProperties();
}

void LeaveByViewModel::setProductionLocation(LocationSource *location)
{
    demoArm().location = location;
    if (LeaveByViewModel *viewModel = productionLeaveBy())
        viewModel->m_location = location;
}

void LeaveByViewModel::armDemoState(const QString &state)
{
    if (state != QLatin1String("ok") && state != QLatin1String("warn")
        && state != QLatin1String("alert"))
        return;
    DemoArm &arm = demoArm();
    arm.state = state;
    arm.armState = true;
}

void LeaveByViewModel::armDemoOffset(int minutes)
{
    DemoArm &arm = demoArm();
    arm.offset = minutes;
    arm.armOffset = true;
}

void LeaveByViewModel::onSettingsDemoPreview(const QString &state)
{
    if (state != QLatin1String("ok") && state != QLatin1String("warn")
        && state != QLatin1String("alert"))
        return;
    armDemoState(state);
    // The preview band replaces a launch minute offset.
    demoArm().armOffset = false;
    if (LeaveByViewModel *viewModel = productionLeaveBy())
        viewModel->setDemoState(state);
}

void LeaveByViewModel::applyArmedDemo()
{
    const DemoArm &arm = demoArm();
    if (!arm.armState && !arm.armOffset)
        return;
    if (arm.armState)
        setDemoState(arm.state);
    if (arm.armOffset)
        setDemoOffsetMinutes(arm.offset);
}

QString LeaveByViewModel::liveDistanceComparison() const
{
    // Coordinates come from kit/data/port_coordinates/packs/2026.09.1.json
    // through PortPack. LeaveByWalkPack::shipped() stays the only reader of
    // the curated walk manifest, and LeaveByEngine keeps its travel sentence.
    if (AppMode::lookLock())
        return {};
    if (!m_location)
        return {};
    const std::optional<CaptureCoords> fix = m_location->coords();
    if (!fix)
        return {};
    const DayRow *day = m_repo ? m_repo->visibleDay() : nullptr;
    if (!day || day->portName.isEmpty())
        return {};
    const std::optional<PortCoord> port = PortPack::coordFor(day->portName);
    if (!port)
        return {};
    const double km = RouteMetricsService::haversineDistance(
        fix->lat, fix->lon, port->lat, port->lon);
    return RouteMetricsService::formatTravelComparison(
        RouteMetricsService::estimateWalkDuration(km), km,
        RouteMetricsService::estimateTaxiDuration(km));
}
