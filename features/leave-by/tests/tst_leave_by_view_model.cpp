// LeaveByViewModel: the repository-to-Leave-by seam, driven by the engine.
//
// Brief 13 PR 3. The ViewModel no longer reads a display `leaveBy` off the
// fixture and no longer holds a threshold of its own. It fills LeaveByInputs
// from ITripRepository plus the shipped walk pack, calls computeLeaveBy once,
// and paints the snapshot. Three things this file has to prove:
//   K6   hasLeaveBy is a rule (port day + a usable all-aboard + a pack hit),
//        never `!leaveBy().isEmpty()` - the shape K6 forbids.
//   F1   the ladder has exactly one body. borderState() and borderColor() route
//        through ladderOf and test no threshold of their own, and a source-level
//        case fails if a `30` ever reappears in the painter.
//   K29  look-lock keeps the authored fixture strings, so the screenshots do not
//        move; every other path paints the engine's answer, because a fixture
//        display string on a live path is the drift ashoreRange() prevents.
#include "TpNoModalDialogs.h"
#include "SessionInstall.h"
#include "TpWriteFile.h"
#include "TpPropertySweep.h"

#include <QtTest>
#include <optional>
#include <QColor>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QStandardItemModel>
#include <QTemporaryDir>
#include <QTime>
#include <QTimeZone>
#include <QTimer>

#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "ITripRepository.h"
#include "LeaveByCache.h"
#include "LeaveByEngine.h"
#include "LeaveByNotifier.h"
#include "platform/INotifierPlatform.h"
#include "LeaveByViewModel.h"
#include "LeaveByWalkPack.h"
#include "media/ILocationSource.h"
#include "SkinCatalogue.h"
#include "SkinController.h"
#include "SyncChip.h"
#include "TimeDomain.h"
#include "fake/FakeTripRepository.h"

#include <memory>
#include <vector>

namespace {

/// A UTC instant that is `minutes` past ship midnight on the Halifax day, given
/// the fixture's -180 offset. The test states the ship clock it means and lets
/// the arithmetic run the other way, exactly as the engine test does.
QDateTime shipClockAt(int minutes, QDate date = QDate(2026, 9, 28))
{
    const QDateTime ship(date,
                         QTime(minutes / 60, minutes - (minutes / 60) * 60),
                         QTimeZone::UTC);
    return ship.addSecs(180 * 60);
}

/// The device wall clock the tests inject. Its only visible effect is the foot
/// Micro, so one fixed value is enough everywhere.
QDateTime deviceClock()
{
    return QDateTime(QDate(2026, 9, 28), QTime(11, 5), QTimeZone::UTC);
}

QString readSource(const QString &relative)
{
    QFile source(QStringLiteral(TP_REPO_ROOT) + QLatin1Char('/') + relative);
    if (!source.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(source.readAll());
}

/// The same source with every `//` comment removed, so a doc comment naming a
/// shape does not pass or fail a structural case on the strength of prose.
QString withoutComments(const QString &text)
{
    const QStringList lines = text.split(QLatin1Char('\n'));
    QStringList kept;
    for (const QString &line : lines) {
        const int slashes = line.indexOf(QStringLiteral("//"));
        kept.append(slashes < 0 ? line : line.left(slashes));
    }
    return kept.join(QLatin1Char('\n'));
}

/// The one clock line the wall clock would produce for the Halifax offset at a
/// given instant, composed the way the engine composes it.
QString shipLineAt(const QDateTime &utc)
{
    const QDateTime ship = TimeDomain::shipTime(utc, -180);
    const int minutes = ship.time().hour() * 60 + ship.time().minute();
    return TimeDomain::formatShip12(minutes) + QStringLiteral(" ship time");
}

/// The Halifax domain row the engine reads, with every term named. Tests that
/// need one term different copy this and change that term.
DayRow halifaxRow()
{
    DayRow row;
    row.date = QDate(2026, 9, 28);
    row.kind = QStringLiteral("port");
    row.portName = QStringLiteral("Halifax");
    row.country = QStringLiteral("Canada");
    row.portTitle = QStringLiteral("Halifax, Canada");
    row.dayNumber = 3;
    row.segmentTimeOffsetMin = -180;
    row.allAboardMin = 990;
    return row;
}

QStringList entriesIn(const QString &dir)
{
    QStringList names = QDir(dir).entryList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
    names.sort();
    return names;
}

/// Marks every answer the cache has written, in the store's own file shape, so
/// that a later write shows up as the mark disappearing.
///
/// A foreign body under the file name would not do since TDD step 3.5: the
/// store refuses to overwrite a collection file it cannot read, so a rewrite
/// would be BLOCKED rather than observed, and the case would pass for the
/// opposite of its reason.
bool markAnswers(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QJsonObject body = QJsonDocument::fromJson(file.readAll()).object();
    file.close();
    QJsonArray marked;
    for (const QJsonValue &value : body.value(QStringLiteral("records")).toArray()) {
        QJsonObject row = value.toObject();
        row.insert(QStringLiteral("inputs_hash"), QStringLiteral("sentinel"));
        marked.append(row);
    }
    if (marked.isEmpty())
        return false;
    body.insert(QStringLiteral("records"), marked);
    return tpWriteFile(path, QJsonDocument(body).toJson());
}

bool markSurvives(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QJsonArray records = QJsonDocument::fromJson(file.readAll())
                                   .object()
                                   .value(QStringLiteral("records"))
                                   .toArray();
    for (const QJsonValue &value : records) {
        if (value.toObject().value(QStringLiteral("inputs_hash")).toString()
            == QStringLiteral("sentinel"))
            return true;
    }
    return false;
}

struct ScheduleCall
{
    QString id;
    QDateTime whenUtc;
    QString body;
};

class FakePlatform : public INotifierPlatform
{
public:
    bool supported() const override { return m_supported; }
    bool permitted() const override { return m_permitted; }

    bool schedule(const QString &id, const QDateTime &whenUtc,
                  const QString &body) override
    {
        calls.append({id, whenUtc, body});
        return m_accepts;
    }

    void cancelAll() override { ++cancels; }

    void setSupported(bool supported) { m_supported = supported; }
    void setPermitted(bool permitted) { m_permitted = permitted; }
    void setAccepts(bool accepts) { m_accepts = accepts; }

    QVector<ScheduleCall> calls;
    int cancels{0};

private:
    bool m_supported{true};
    bool m_permitted{true};
    bool m_accepts{true};
};

} // namespace

class TstLeaveByViewModel : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    // Seam I - the ViewModel over the engine, look-lock off
    void chromeWordCountPinsTheBoundStrings();
    void leaveByPaintsTheSharedChip();
    void leaveByHoldsNoChipBodyOfItsOwn();
    void leaveByReadsTheEngine();
    void leaveByReadsEveryProperty();
    void leaveByMetaIsComposedFromTheSnapshot();
    void clockLineIsTheShipClock();
    void aLiveShipClockDrivesTheSlackAndTheLadder();
    void journeyProgressIsZeroWithoutAnArrival();
    void journeyProgressFollowsTheArrivalWindow();
    void aSeaDayHasNoLeaveByAndNoReason();
    void anUnknownPortNamesTheMissingWalkTime();
    void aMissingAllAboardNamesItself();
    void aPortDayWithoutAnOffsetStillPaintsTheNumeral();
    void leaveByWithoutRepositoryIsEmpty();
    void bufferAndModeAreDeviceLocalTerms();
    void theEngineAndTheFixtureDisplayStringDiverge();

    // Seam N - the PR 6 binds: the subtraction disclosure, the chip, the foot
    void subtractionRowsExposeLabelMinutesAndText();
    void subtractionRowsGuardTheIndexAndTheRole();
    void subtractionRowsAreEmptyWithoutALeaveBy();
    void subtractionRowsFollowTheSnapshot();
    void subtractionLabelIsOneWordAndTheScreenPaintsNoLiteral();
    void primaryActionFollowsTheLiveLadder();
    void deviceClockLineIsThePhoneClockNotTheShipClock();
    void unavailableReasonNamesEachBlockedPath();
    void portAgentComesFromTheShippedPack();
    void syncChipIsTheSharedComposition();
    void lookLockHidesTheSubtractionAndThePhoneClock();
    void everyNewBindNameIsInTheWordBudgetList();

    // Seam I2 - the ladder has exactly one body
    void borderStateReadsTheSnapshotLadder();
    void borderColorNeverDisagreesWithBorderState_data();
    void borderColorNeverDisagreesWithBorderState();
    void thePainterHoldsNoThresholdBody();

    // Seam J - look-lock (K29)
    void lookLockPaintsTheAuthoredFixtureStrings();
    void lookLockRunsNoTick();
    void lookLockKeepsHasLeaveByOnTheK6Rule();
    void lookLockOnASeaDayStillHidesTheCue();
    void leavingLookLockRestoresTheEngineStrings();
    void lookLockClockLineDropsASpaceWhenAHalfIsEmpty();
    void lookLockJourneyProgressClamped_data();
    void lookLockJourneyProgressClamped();

    // Seam K - the tick (K8)
    void theTickIsASecondTimerWhenNotLookLocked();
    void aTickThatChangesOnlyTheMinuteEmitsTheClockOnly();
    void aTickAcrossALadderBoundaryEmitsTheAlertProperties();
    void aTickThatChangesNothingEmitsNothing();
    void clearingTheTestClockRestoresTheWallClock();
    void theViewModelHoldsNoChannelNoFileAndNoSettings();

    // Seam L - the demo lever (C5)
    void demoStateSetsBorderState_data();
    void demoStateSetsBorderState();
    void demoOffsetShiftsTheSlackAndTheLadder_data();
    void demoOffsetShiftsTheSlackAndTheLadder();
    void anInactiveDemoKeepsTheStaleLadderCalm();
    void repeatedOffsetDoesNotEmit();
    void unknownDemoStateIsANoOp();
    void demoAndClockApiAreNotQml();

    // Repository wiring, unchanged behaviour
    void slackChangeNotifiesOnlyTheAlertProperties();
    void skinCycleEmitsBorderColorChanged();
    void setFixtureNotifiesOnce();
    void leaveByNotifiesWhenAnEngineInputChanges();
    void setFixtureDisconnectsTheOldFixture();
    void fixtureBannerReadsTheLabel();
    void leaveByChromeStringsAreComposed();
    void groupRowsExposeBehindAndDotColor();
    void groupRowAlertIsBehind();
    void singletonFactoryWiresTheFixture();
    void seaDayHidesTheCueAndLiveRestoresHalifax();

    void createWithNoAttachHookServesTheFixture();
    void aLiveRowDrivesTheEngineWithNoBranchOnSource();
    void aLiveDayWithoutAnAllAboardNamesTheMissingHalf();

    // Seam 4 - Brief 14, the group feed and the four share slots. Channel-less:
    // the feed arrives as {listed, raw items} and nothing here names a
    // transport, which is the whole point of the seam PR 3 later drives.
    void noFeedAndNoUrlKeepsTheFixtureRows();
    void aConfiguredUrlWithNoFeedPaintsNoGroupRows();
    void aFeedThatHasNotListedPaintsNoGroupRows();
    void aListedFeedPaintsComposedLinesAndNeverTheFixture();
    void aListedButEmptyFeedHidesTheWholeCard();
    void aStoredLineInTheFeedIsNeverPainted();
    void theFeedSortsTightestSlackFirst();
    void aDayWithNoLeaveByPaintsNoGroupRows();
    void shareWithNoChannelCanOnlyRefuse();
    void anUnknownStatusRefusesWithTheFirstLine();
    void everyRefusalLineIsAConstantOfFourOrFiveWords();
    void theFourShareLabelsAreFrozen();
    void theScreenHidesTheCardAndPaintsTheShareRow();

    void theFeedArrivesThroughTheRepositorySeam();
    void aRepositoryWithNoGroupChannelLeavesTheFixtureRungAlone();
    void shareAsTheServiceLoginSaysTheLoginCannotShare();
    void shareWithNoResolvedDaySaysThereIsNoDayYet();
    void aQueuedShareSaysItIsWaitingForSignal();
    void aRefusedShareSaysTheServerSaidNo();
    void aSettledShareClearsTheLine();
    void theTapCarriesTheTapTimeSlackAndNothingElse();

    void leaveByReadsFakeRepository();
    void leaveByCreateWiresFixtureRepository();
    void aLiveComputeWritesAndAFixtureComputeDoesNot();
    void anUnchangedInputsHashDoesNotWriteAgain();
    void changedInputsWriteAgain();
    void aDemoActiveComputeWritesNothing();
    void aLookLockedPaintWritesNothing();
    void aViewModelWithNoCacheRootTouchesNoFile();
    void aQuietRepositoryRepaintsFromTheCache();
    void aSeaDayDoesNotReadHalifaxsFile();
    void anInFlightRefreshDoesNotClearThePaintedLastGood();
    void alarmStateIsNotScheduledUnderLookLockAndDemo();
    void aDeniedPermissionStillPaintsTheCountdown();
    void theClockChangeAdvisoryIsEmptyWithoutARepository();
    void theClockChangeAdvisoryNamesTonightsChange();
    void theClockChangeAdvisoryIsEmptyWhenTheClockHolds();
    void theClockChangeAdvisoryIsHiddenUnderLookLock();
    void aFixAndAPortCoordinateReplaceTheCuratedLocationSentence();
    void noFixNoPortOrLookLockLeavesTheCuratedLocationSentence();
    void sharingWithoutARepositoryNamesTheMissingChannel();
    void clearDemoReturnsTheLiveSlackAndSaysSo();
    void theArmedLaunchFlagsLandWhenARepositoryIsAttached();

private:
    ITripRepository *wrap(FixtureTrip *trip)
    {
        if (!trip)
            return nullptr;
        m_repos.push_back(std::make_unique<FixtureRepository>(trip));
        return m_repos.back().get();
    }

    FixtureTrip m_fixture{nullptr};
    std::vector<std::unique_ptr<FixtureRepository>> m_repos;
};

static QColor ladderColor(const QString &state)
{
    const SkinTokens &tokens = SkinController::instance()->tokens();
    if (state == QLatin1String("warn"))
        return tokens.warn;
    if (state == QLatin1String("alert"))
        return tokens.alert;
    return tokens.ok;
}

void TstLeaveByViewModel::init()
{
    m_repos.clear();
    SkinController::setLookLock(false);
    QVERIFY(m_fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
}

void TstLeaveByViewModel::cleanup()
{
    SkinController::setLookLock(false);
    SkinController::instance()->setSkin(QStringLiteral("programme"));
    // Seam M. Both attach hooks are process statics, so a case that sets one
    // would otherwise decide what the next case measures.
    SessionInstall::clear();
}

// ---------------------------------------------------------------- Seam I ----

static int wordCount(const QString &text)
{
    return text.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts).size();
}

void TstLeaveByViewModel::chromeWordCountPinsTheBoundStrings()
{
    LeaveByViewModel leaveBy(nullptr);
    leaveBy.setClock(FixedClock(QDateTime(QDate(2026, 9, 28), QTime(17, 47), QTimeZone::UTC), QDateTime(QDate(2026, 9, 28), QTime(11, 5), QTimeZone::UTC)));
    leaveBy.setTripRepository(wrap(&m_fixture));
    const int leaveByWords = wordCount(leaveBy.clockLine())
        + wordCount(leaveBy.positionLabel())
        + wordCount(leaveBy.leaveBy())
        + wordCount(leaveBy.leaveByMeta())
        + wordCount(leaveBy.locationTitle())
        + wordCount(leaveBy.locationMeta())
        + wordCount(leaveBy.slackLine())
        + wordCount(leaveBy.groupTitle())
        + wordCount(leaveBy.fixtureBanner())
        + wordCount(leaveBy.liveLine())
        + wordCount(leaveBy.pageTitle())
        + wordCount(leaveBy.leaveByLabel())
        + wordCount(leaveBy.standbyTitle())
        + wordCount(leaveBy.standbyMeta())
        + wordCount(leaveBy.backLabel())
        + wordCount(leaveBy.primaryAction())
        + wordCount(leaveBy.deviceClockLine())
        + wordCount(leaveBy.portAgent())
        + wordCount(leaveBy.unavailableReason())
        + wordCount(leaveBy.syncChip())
        + wordCount(leaveBy.subtractionLabel())
        + wordCount(leaveBy.alarmState())
        + wordCount(leaveBy.shareHeadingBackLabel())
        + wordCount(leaveBy.shareAtPierLabel())
        + wordCount(leaveBy.shareStillOutLabel())
        + wordCount(leaveBy.shareStopLabel())
        + wordCount(leaveBy.shareRefusalLine());
    QCOMPARE(leaveByWords, 70);
    QVERIFY2(leaveByWords <= 70,
             "K22: the pin is the ceiling - chrome may ratchet down, never grow");
}

void TstLeaveByViewModel::leaveByPaintsTheSharedChip()
{
    FakeTripRepository repo;
    repo.setSource(Source::LastGood);
    DayRow row = halifaxRow();
    repo.setVisibleRow(row);
    repo.setState(SyncState::Failed);
    LeaveByViewModel leaveBy(nullptr);
    leaveBy.setTripRepository(&repo);
    const QString expected =
        SyncChip::compose(repo.state(), repo.occasionState(), repo.pending().size());
    QVERIFY(!expected.isEmpty());
    QCOMPARE(leaveBy.syncChip(), expected);
    LeaveByViewModel bare(nullptr);
    QVERIFY(bare.syncChip().isEmpty());
}

void TstLeaveByViewModel::leaveByHoldsNoChipBodyOfItsOwn()
{
    const QString relative = QStringLiteral("/features/leave-by/LeaveByViewModel.cpp");
    QFile source(QStringLiteral(TP_REPO_ROOT) + relative);
    QVERIFY2(source.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(relative));
    const QString body = QString::fromUtf8(source.readAll());
    QVERIFY2(!body.contains(QStringLiteral("0x26C5")), qPrintable(relative));
    QVERIFY2(!body.contains(QStringLiteral("0x26A0")), qPrintable(relative));
    QVERIFY2(body.contains(QStringLiteral("SyncChip::compose")), qPrintable(relative));
}

void TstLeaveByViewModel::leaveByReadsTheEngine()
{
    // K22. 990 - (17 walk + 0 contingency + 15 buffer) = 958 -> 3:58. The
    // fixture's authored "3:05" is Jill's mockup and is not this number.
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(vm.leaveBy(), QStringLiteral("3:58"));
    QVERIFY(vm.hasLeaveBy());
    QVERIFY(vm.unavailableReason().isEmpty());
    QCOMPARE(vm.clockLine(), QStringLiteral("2:47 ship time"));
    // K16. No last-known place and no fix until the maps brief.
    QCOMPARE(vm.positionLabel(), QStringLiteral("No fix"));
    QVERIFY(vm.locationTitle().isEmpty());
    QCOMPARE(vm.locationMeta(), QStringLiteral("17 min walk %1 8 min taxi")
                                    .arg(QChar(0x00B7)));
    QCOMPARE(vm.groupTitle(), QStringLiteral("YOUR GROUP"));
    QVERIFY(vm.groupRows());
    QCOMPARE(vm.groupRows()->rowCount(), 2);
    QVERIFY(!vm.deviceClockLine().isEmpty());
}

void TstLeaveByViewModel::leaveByReadsEveryProperty()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    tpSweepProperties(&vm);
}

void TstLeaveByViewModel::leaveByMetaIsComposedFromTheSnapshot()
{
    // Same shape as before; the source is the engine, not two fixture keys.
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.leaveByMeta(),
             QStringLiteral("All aboard 4:30 %1 17 min walk + buffer")
                 .arg(QChar(0x00B7)));

    // No leave-by, no sentence: half of one would read as a real all-aboard.
    LeaveByViewModel bare(nullptr);
    QVERIFY(bare.leaveByMeta().isEmpty());
}

void TstLeaveByViewModel::clockLineIsTheShipClock()
{
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.clockLine(), QStringLiteral("2:47 ship time"));
}

void TstLeaveByViewModel::aLiveShipClockDrivesTheSlackAndTheLadder()
{
    // Ship 16:00 on the Halifax day: 958 - 960 = -2, which is past the leave-by.
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(16 * 60), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(vm.slackMinutes(), -2);
    QCOMPARE(vm.borderState(), QStringLiteral("alert"));
    QCOMPARE(vm.borderColor(), ladderColor(QStringLiteral("alert")));
    QCOMPARE(vm.slackLine(), QStringLiteral("Take a taxi"));
    QCOMPARE(vm.primaryAction(), QStringLiteral("Take a taxi"));
}

void TstLeaveByViewModel::journeyProgressIsZeroWithoutAnArrival()
{
    // K17. The fixture's authored 0.62 is a look-lock number; the engine has no
    // arrival to measure against, so the arc is at zero on this path.
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.journeyProgress(), 0.0);
}

void TstLeaveByViewModel::journeyProgressFollowsTheArrivalWindow()
{
    DayRow row = halifaxRow();
    row.arrivalMin = 8 * 60; // 480. leave-by 957, so the window is 477 wide.
    FakeTripRepository repo;
    repo.setVisible(m_fixture.data());
    repo.setVisibleRow(row);

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(480 + 477 / 2), deviceClock()));
    vm.setTripRepository(&repo);
    QVERIFY(vm.journeyProgress() > 0.4);
    QVERIFY(vm.journeyProgress() < 0.6);
}

void TstLeaveByViewModel::aSeaDayHasNoLeaveByAndNoReason()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QVERIFY(m_fixture.selectPrevDay());
    QCOMPARE(m_fixture.data().dayKind, QStringLiteral("sea"));

    QVERIFY(!vm.hasLeaveBy());
    QVERIFY(vm.leaveBy().isEmpty());
    // A sea day is not a failure, so it names nothing.
    QVERIFY(vm.unavailableReason().isEmpty());
}

void TstLeaveByViewModel::anUnknownPortNamesTheMissingWalkTime()
{
    // K11. A port the curated pack does not know paints no time at all: a
    // leave-by built out of the buffer alone would look authoritative.
    DayRow row = halifaxRow();
    row.portName = QStringLiteral("Nowhere");
    FakeTripRepository repo;
    repo.setVisible(m_fixture.data());
    repo.setVisibleRow(row);

    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    QVERIFY(!vm.hasLeaveBy());
    QVERIFY(vm.leaveBy().isEmpty());
    QCOMPARE(vm.unavailableReason(), QStringLiteral("walk time unknown"));
}

void TstLeaveByViewModel::aMissingAllAboardNamesItself()
{
    // The live path until migration 013 reaches :8091 - a port day with no
    // canonical all-aboard. It says so rather than painting a guess.
    DayRow row = halifaxRow();
    row.allAboardMin.reset();
    FakeTripRepository repo;
    repo.setVisible(m_fixture.data());
    repo.setVisibleRow(row);

    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    QVERIFY(!vm.hasLeaveBy());
    QCOMPARE(vm.unavailableReason(), QStringLiteral("all aboard time unknown"));
}

void TstLeaveByViewModel::aPortDayWithoutAnOffsetStillPaintsTheNumeral()
{
    // C1. The numeral is ship-time minute arithmetic with no clock read in it,
    // so an unknown offset blocks the live half and never the leave-by.
    DayRow row = halifaxRow();
    row.segmentTimeOffsetMin.reset();
    FakeTripRepository repo;
    repo.setVisible(m_fixture.data());
    repo.setVisibleRow(row);

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(16 * 60), deviceClock()));
    vm.setTripRepository(&repo);

    QVERIFY(vm.hasLeaveBy());
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:58"));
    QCOMPARE(vm.clockLine(), QStringLiteral("ship clock unknown"));
    QCOMPARE(vm.slackMinutes(), 0);
    QCOMPARE(vm.borderState(), QStringLiteral("ok"));
    QVERIFY(vm.slackLine().isEmpty());
}

void TstLeaveByViewModel::leaveByWithoutRepositoryIsEmpty()
{
    LeaveByViewModel vm(nullptr);
    QVERIFY(vm.leaveBy().isEmpty());
    QVERIFY(!vm.hasLeaveBy());
    QVERIFY(vm.leaveByMeta().isEmpty());
    QVERIFY(vm.clockLine().isEmpty());
    QVERIFY(vm.locationMeta().isEmpty());
    QVERIFY(vm.slackLine().isEmpty());
    QVERIFY(vm.fixtureBanner().isEmpty());
    QCOMPARE(vm.journeyProgress(), 0.0);
    QCOMPARE(vm.slackMinutes(), 0);
    QVERIFY(vm.groupRows());
    QCOMPARE(vm.groupRows()->rowCount(), 0);
    // K10. Nothing known is not an alarm.
    QCOMPARE(vm.borderState(), QStringLiteral("ok"));
    QCOMPARE(vm.borderColor(), ladderColor(QStringLiteral("ok")));
}

void TstLeaveByViewModel::bufferAndModeAreDeviceLocalTerms()
{
    // K12, K13. Both terms exist only on the device, which is the reason there
    // is no server half of this engine. They default to the pack's own
    // default_buffer_min and to walking until a control sets them.
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:58")); // 990 - (17 + 0 + 15)

    vm.setBufferMinutes(45);
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:28")); // 990 - (17 + 0 + 45)

    vm.setMode(QStringLiteral("taxi"));
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:32")); // 990 - (8 + 5 + 45)
    QCOMPARE(vm.leaveByMeta(),
             QStringLiteral("All aboard 4:30 %1 8 min taxi + buffer")
                 .arg(QChar(0x00B7)));

    // Setting either to what it already is repaints nothing: the delta is
    // computed off the snapshot, so there is no second equality guard to keep
    // in step with the first.
    QSignalSpy fixture(&vm, &LeaveByViewModel::fixtureChanged);
    vm.setBufferMinutes(45);
    vm.setMode(QStringLiteral("taxi"));
    QCOMPARE(fixture.count(), 0);
}

void TstLeaveByViewModel::theEngineAndTheFixtureDisplayStringDiverge()
{
    // K22, stated as a test so the divergence is deliberate and visible: the
    // authored fixture string stays "3:05" for the look-lock screenshots while
    // the engine paints "3:58". Retuning either to match the other is forbidden.
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(m_fixture.data().leaveBy, QStringLiteral("3:05"));
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:58"));
}

// ---------------------------------------------------------------- Seam N ----
//
// PR 6. The screen stops being a numeral with no working: the subtraction
// column app-spec 6.2 specifies is bound behind a disclosure, the phone clock
// joins the ship clock at the foot, the blocked paths say why, and the sync
// strip Today already paints is reused rather than re-composed.

void TstLeaveByViewModel::subtractionRowsExposeLabelMinutesAndText()
{
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    QAbstractItemModel *model = vm.subtractionRows();
    QVERIFY(model);
    const QHash<int, QByteArray> roles = model->roleNames();
    QCOMPARE(roles.size(), 3);
    QVERIFY(roles.values().contains("label"));
    QVERIFY(roles.values().contains("minutes"));
    QVERIFY(roles.values().contains("text"));

    // Halifax, walking: 16:30 all aboard, minus 17 walk and 15 buffer. No
    // tender, no queue and no walking contingency, so none of those three
    // prints - a row reading "tender" with nothing taken off would invite the
    // reader to believe there was one.
    QCOMPARE(model->rowCount(), 4);
    const int label = roles.key("label");
    const int minutes = roles.key("minutes");
    const int text = roles.key("text");
    const QChar minus(0x2212);
    QCOMPARE(model->data(model->index(0, 0), label).toString(),
             QStringLiteral("all aboard"));
    QCOMPARE(model->data(model->index(0, 0), minutes).toInt(), 990);
    QCOMPARE(model->data(model->index(0, 0), text).toString(), QStringLiteral("4:30"));
    QCOMPARE(model->data(model->index(1, 0), label).toString(), QStringLiteral("walk"));
    QCOMPARE(model->data(model->index(1, 0), text).toString(),
             QString(minus) + QStringLiteral("17"));
    // app-spec 1093 spells the buffer row "your buffer", not "buffer".
    QCOMPARE(model->data(model->index(2, 0), label).toString(),
             QStringLiteral("your buffer"));
    QCOMPARE(model->data(model->index(2, 0), minutes).toInt(), 15);
    QCOMPARE(model->data(model->index(3, 0), label).toString(),
             QStringLiteral("leave by"));
    QCOMPARE(model->data(model->index(3, 0), text).toString(), vm.leaveBy());
}

void TstLeaveByViewModel::subtractionRowsGuardTheIndexAndTheRole()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QAbstractItemModel *model = vm.subtractionRows();
    QVERIFY(model);

    // Error cases, the same three the group rows guard against: no index, a
    // role nobody declared, and an index belonging to somebody else's model.
    QVERIFY(!model->data(QModelIndex(), Qt::DisplayRole).isValid());
    QVERIFY(!model->data(model->index(0, 0), Qt::DisplayRole).isValid());
    QCOMPARE(model->rowCount(model->index(0, 0)), 0);

    QStandardItemModel other;
    other.appendRow(new QStandardItem(QStringLiteral("x")));
    QVERIFY(!model->data(other.index(0, 0),
                         model->roleNames().key("label")).isValid());
}

void TstLeaveByViewModel::subtractionRowsAreEmptyWithoutALeaveBy()
{
    // A screen with no leave-by has no working to show, so the disclosure has
    // nothing to open and the affordance hides with it.
    DayRow sea = halifaxRow();
    sea.kind = QStringLiteral("sea");
    sea.portName.clear();
    FakeTripRepository repo;
    repo.setVisible(m_fixture.data());
    repo.setVisibleRow(sea);
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(&repo);

    QVERIFY(!vm.hasLeaveBy());
    QCOMPARE(vm.subtractionRows()->rowCount(), 0);

    // No repository at all is the same answer.
    LeaveByViewModel bare(nullptr);
    QCOMPARE(bare.subtractionRows()->rowCount(), 0);
}

void TstLeaveByViewModel::subtractionRowsFollowTheSnapshot()
{
    // A device-local term moves the working, so the column moves with it.
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));
    QAbstractItemModel *model = vm.subtractionRows();
    QCOMPARE(model->rowCount(), 4);

    vm.setMode(QStringLiteral("taxi"));
    // Taxi adds the 5 min contingency row the walk mode has none of.
    QCOMPARE(model->rowCount(), 5);
    QCOMPARE(model->data(model->index(1, 0), model->roleNames().key("label")).toString(),
             QStringLiteral("taxi"));

    // A tick that changes nothing must not reset the view under the reader's
    // finger, so the model is only rebuilt when the rows actually differ.
    QSignalSpy reset(model, &QAbstractItemModel::modelReset);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 48), deviceClock()));
    QCOMPARE(reset.count(), 0);
}

void TstLeaveByViewModel::subtractionLabelIsOneWordAndTheScreenPaintsNoLiteral()
{
    LeaveByViewModel vm(nullptr);
    QCOMPARE(vm.subtractionLabel(), QStringLiteral("?"));
    QCOMPARE(vm.subtractionLabel().simplified().split(QLatin1Char(' '),
                                                      Qt::SkipEmptyParts).size(),
             1);

    // Structural. CHROME_BUDGET measures exactly 23 of 23, so one `text: "..."`
    // literal anywhere under client/qml fails the word gate at 24. The
    // disclosure affordance is a bind for that reason, and this case fails
    // before the gate does if a literal creeps back into this screen.
    const QString screen = readSource(QStringLiteral("features/leave-by/qml/LeaveByScreen.qml"));
    QVERIFY(!screen.isEmpty());
    QVERIFY2(!withoutComments(screen).contains(QStringLiteral("text: \"")),
             "LeaveByScreen.qml must bind every painted string, never spell one");
    QVERIFY(screen.contains(QStringLiteral("text: LeaveBy.subtractionLabel")));
}

void TstLeaveByViewModel::primaryActionFollowsTheLiveLadder()
{
    // R5. The taxi is offered against a live alert and against nothing else.
    LeaveByViewModel calm(nullptr);
    calm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    calm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(calm.borderState(), QStringLiteral("ok"));
    QCOMPARE(calm.primaryAction(), QStringLiteral("Start back"));

    LeaveByViewModel late(nullptr);
    late.setClock(FixedClock(shipClockAt(16 * 60), deviceClock()));
    late.setTripRepository(wrap(&m_fixture));
    QCOMPARE(late.borderState(), QStringLiteral("alert"));
    QCOMPARE(late.primaryAction(), QStringLiteral("Take a taxi"));

    // An alert-shaped stale slack is not an alert: with no clock the ladder
    // stays calm (K10) and the control must not shout.
    DayRow noOffset = halifaxRow();
    noOffset.segmentTimeOffsetMin.reset();
    FakeTripRepository repo;
    repo.setVisible(m_fixture.data());
    repo.setVisibleRow(noOffset);
    LeaveByViewModel stale(nullptr);
    stale.setTripRepository(&repo);
    QCOMPARE(stale.primaryAction(), QStringLiteral("Start back"));
}

void TstLeaveByViewModel::deviceClockLineIsThePhoneClockNotTheShipClock()
{
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(vm.clockLine(), QStringLiteral("2:47 ship time"));
    QCOMPARE(vm.deviceClockLine(), QStringLiteral("11:05 phone time"));
    // The whole point of the foot Micro (K16): the two clocks disagree, and the
    // traveller can see which one the numeral is in.
    QVERIFY(vm.deviceClockLine() != vm.clockLine());

    // A device instant that is not a clock at all paints no phone line rather
    // than a fabricated midnight.
    LeaveByViewModel bad(nullptr);
    bad.setClock(FixedClock(shipClockAt(14 * 60 + 47), QDateTime()));
    bad.setTripRepository(wrap(&m_fixture));
    QVERIFY(bad.deviceClockLine().isEmpty());
}

void TstLeaveByViewModel::unavailableReasonNamesEachBlockedPath()
{
    // Expected: a day with a leave-by claims nothing is missing.
    LeaveByViewModel good(nullptr);
    good.setTripRepository(wrap(&m_fixture));
    QVERIFY(good.hasLeaveBy());
    QVERIFY(good.unavailableReason().isEmpty());

    DayRow noAllAboard = halifaxRow();
    noAllAboard.allAboardMin.reset();
    FakeTripRepository missing;
    missing.setVisible(m_fixture.data());
    missing.setVisibleRow(noAllAboard);
    LeaveByViewModel a(nullptr);
    a.setTripRepository(&missing);
    QCOMPARE(a.unavailableReason(), QStringLiteral("all aboard time unknown"));

    DayRow strange = halifaxRow();
    strange.portName = QStringLiteral("Atlantis");
    FakeTripRepository unknownPort;
    unknownPort.setVisible(m_fixture.data());
    unknownPort.setVisibleRow(strange);
    LeaveByViewModel b(nullptr);
    b.setTripRepository(&unknownPort);
    QCOMPARE(b.unavailableReason(), QStringLiteral("walk time unknown"));

    // Boundary: a curated leg longer than the shore day. The screen says so
    // rather than painting a negative clock.
    LeaveByViewModel c(nullptr);
    c.setTripRepository(wrap(&m_fixture));
    c.setBufferMinutes(2000);
    QVERIFY(!c.hasLeaveBy());
    QCOMPARE(c.unavailableReason(), QStringLiteral("not enough time ashore"));

    // A sea day is not a blocked port day; it has nothing to explain.
    DayRow seaRow = halifaxRow();
    seaRow.kind = QStringLiteral("sea");
    FakeTripRepository sea;
    sea.setVisible(m_fixture.data());
    sea.setVisibleRow(seaRow);
    LeaveByViewModel d(nullptr);
    d.setTripRepository(&sea);
    QVERIFY(d.unavailableReason().isEmpty());
}

void TstLeaveByViewModel::portAgentComesFromTheShippedPack()
{
    // The pack is the only source of an agent number: the ViewModel copies the
    // entry's field and composes nothing. Every shipped entry's port_agent is
    // still empty pending Kelby's pass, so this asserts the wiring against the
    // pack rather than against a literal - the day he fills Halifax in, this
    // case follows the pack and a ViewModel that stopped reading it fails.
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.portAgent(),
             LeaveByWalkPack::shipped().lookup(QStringLiteral("Halifax")).portAgent);

    // Edge: a port the pack does not carry has no agent, and no repository at
    // all has none either.
    DayRow strange = halifaxRow();
    strange.portName = QStringLiteral("Atlantis");
    FakeTripRepository unknownPort;
    unknownPort.setVisible(m_fixture.data());
    unknownPort.setVisibleRow(strange);
    LeaveByViewModel b(nullptr);
    b.setTripRepository(&unknownPort);
    QVERIFY(b.portAgent().isEmpty());

    LeaveByViewModel bare(nullptr);
    QVERIFY(bare.portAgent().isEmpty());
}

void TstLeaveByViewModel::syncChipIsTheSharedComposition()
{
    // C4. One chip, two screens. Leave-by composes nothing of its own; the
    // cross-screen equality case lives in tst_hero_chrome beside Today's.
    FakeTripRepository repo;
    repo.setVisible(m_fixture.data());
    repo.setVisibleRow(halifaxRow());
    repo.setState(SyncState::Failed);
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    QCOMPARE(vm.syncChip(),
             SyncChip::compose(repo.state(), repo.occasionState(),
                               repo.pending().size()));
    QVERIFY(!vm.syncChip().isEmpty());

    // A repository that has nothing to report leaves the strip absent.
    repo.setState(SyncState::Ready);
    vm.setTripRepository(nullptr);
    vm.setTripRepository(&repo);
    QVERIFY(vm.syncChip().isEmpty());

    LeaveByViewModel bare(nullptr);
    QVERIFY(bare.syncChip().isEmpty());
}

void TstLeaveByViewModel::lookLockHidesTheSubtractionAndThePhoneClock()
{
    // K29. Look-lock is a still frame of Jill's mockup. The authored numeral is
    // "3:05" and the engine's working ends at "3:58", so a column opened over
    // the mockup would contradict the number above it; and a live phone clock
    // would make every screenshot differ from the last. Both are absent, which
    // is why this PR moves no look-lock screenshot.
    SkinController::setLookLock(true);
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(vm.leaveBy(), QStringLiteral("3:05"));
    QCOMPARE(vm.subtractionRows()->rowCount(), 0);
    QVERIFY(vm.deviceClockLine().isEmpty());
    // The control still reads off the authored slack, not off the wall clock,
    // for the same reason: a mockup that flips on the day of sailing is not a
    // still frame. The fixture's slack is calm, so the calm word shows.
    QCOMPARE(vm.primaryAction(), QStringLiteral("Start back"));

    SkinController::setLookLock(false);
    LeaveByViewModel live(nullptr);
    live.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    live.setTripRepository(wrap(&m_fixture));
    QVERIFY(live.subtractionRows()->rowCount() > 0);
    QVERIFY(!live.deviceClockLine().isEmpty());
}

void TstLeaveByViewModel::everyNewBindNameIsInTheWordBudgetList()
{
    // Structural, in the shape of tst_hero_chrome's Today.syncChip case: a bind
    // the gate does not know fails with "unknown bind names", so every name the
    // screen paints has to be declared, and a rename fails here first.
    QFile gate(QStringLiteral(TP_CLIENT_ROOT) + QStringLiteral("/tools/word_budget_check.py"));
    QVERIFY2(gate.open(QIODevice::ReadOnly), "word_budget_check.py is missing");
    const QString body = QString::fromUtf8(gate.readAll());
    const QString screen = readSource(QStringLiteral("features/leave-by/qml/LeaveByScreen.qml"));
    QVERIFY(!screen.isEmpty());
    for (const QString &name : {QStringLiteral("primaryAction"),
                                QStringLiteral("deviceClockLine"),
                                QStringLiteral("portAgent"),
                                QStringLiteral("unavailableReason"),
                                QStringLiteral("syncChip"),
                                QStringLiteral("subtractionLabel"),
                                // Brief 14 K17, K22. The four share slots and
                                // the refusal line beneath them.
                                QStringLiteral("shareHeadingBackLabel"),
                                QStringLiteral("shareAtPierLabel"),
                                QStringLiteral("shareStillOutLabel"),
                                QStringLiteral("shareStopLabel"),
                                QStringLiteral("shareRefusalLine")}) {
        const QString bind = QStringLiteral("LeaveBy.") + name;
        // Either bind form the gate now reads: `text:` directly, or `label:`
        // through the one reusable share slot. A name bound neither way is a
        // dead CHROME entry, which is the rot this case exists to catch.
        QVERIFY2(screen.contains(QStringLiteral("text: ") + bind)
                     || screen.contains(QStringLiteral("label: ") + bind),
                 qPrintable(bind));
        QVERIFY2(body.contains(QLatin1Char('"') + bind + QLatin1Char('"')),
                 qPrintable(bind));
    }
    // And the gate really does read that second form, rather than the four
    // labels passing this case while the gate never sees them.
    QVERIFY(body.contains(QStringLiteral("(?:text|label):")));
}

// --------------------------------------------------------------- Seam I2 ----

void TstLeaveByViewModel::borderStateReadsTheSnapshotLadder()
{
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));
    // 958 - 887 = 71, comfortably calm.
    QCOMPARE(vm.slackMinutes(), 71);
    QCOMPARE(vm.borderState(), ladderOf(71));
}

void TstLeaveByViewModel::borderColorNeverDisagreesWithBorderState_data()
{
    QTest::addColumn<int>("shipMinutes");
    QTest::addColumn<QString>("expected");

    // Driven through the clock, which is the only thing that moves the ladder
    // on the live path. leave-by is 958.
    QTest::newRow("calm") << 14 * 60 + 47 << "ok";
    QTest::newRow("ok boundary at 30") << 928 << "ok";
    QTest::newRow("warn boundary at 29") << 929 << "warn";
    QTest::newRow("warn boundary at 0") << 958 << "warn";
    QTest::newRow("alert boundary at -1") << 959 << "alert";
    QTest::newRow("alert deep") << 23 * 60 << "alert";
}

void TstLeaveByViewModel::borderColorNeverDisagreesWithBorderState()
{
    QFETCH(int, shipMinutes);
    QFETCH(QString, expected);

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(shipMinutes), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(vm.borderState(), expected);
    // The structural half: the colour is a map of the state, so the two can
    // never disagree about the same inputs.
    QCOMPARE(vm.borderColor(), ladderColor(vm.borderState()));
}

void TstLeaveByViewModel::thePainterHoldsNoThresholdBody()
{
    // F1. Before this brief the painter carried two hand-copies of
    // `< 0 alert / < 30 warn / else ok` over the fixture's slackMinutes. Both
    // are deleted; the one body is ladderOf, in the engine header. A `30`
    // anywhere in the painter is that copy coming back, including the demo
    // lever's target, which was itself a copy of the ladder's boundary.
    const QString body =
        withoutComments(readSource(QStringLiteral("features/leave-by/LeaveByViewModel.cpp")));
    QVERIFY(!body.isEmpty());
    QVERIFY2(!body.contains(QStringLiteral("30")), "no threshold literal");
    QVERIFY(body.contains(QStringLiteral("ladderOf")));
}

// ---------------------------------------------------------------- Seam J ----

void TstLeaveByViewModel::lookLockPaintsTheAuthoredFixtureStrings()
{
    // K29. The screenshots under client/docs/look-lock are Jill's, and the
    // engine's numbers are not hers. Under look-lock the authored strings win.
    SkinController::setLookLock(true);
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(vm.leaveBy(), QStringLiteral("3:05"));
    QCOMPARE(vm.clockLine(), QStringLiteral("2:47 ship time"));
    QCOMPARE(vm.slackMinutes(), 80);
    QCOMPARE(vm.positionLabel(), QStringLiteral("GPS"));
    QCOMPARE(vm.journeyProgress(), 0.62);
    QCOMPARE(vm.locationTitle(), QStringLiteral("You're near the Citadel"));
    QCOMPARE(vm.slackLine(), QStringLiteral("Plenty of time if you leave soon"));
    QCOMPARE(vm.leaveByMeta(),
             QStringLiteral("All aboard 4:30 %1 17 min walk + buffer")
                 .arg(QChar(0x00B7)));
    QCOMPARE(vm.borderState(), QStringLiteral("ok"));
}

void TstLeaveByViewModel::lookLockRunsNoTick()
{
    SkinController::setLookLock(true);
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QTimer *tick = vm.findChild<QTimer *>();
    QVERIFY(tick);
    QVERIFY(!tick->isActive());
}

void TstLeaveByViewModel::lookLockKeepsHasLeaveByOnTheK6Rule()
{
    // C6. No look-lock exception is needed anywhere: Halifax is a port day, it
    // carries a canonical all-aboard, and the pack knows it, so K6's rule
    // already answers true. Look-lock overrides strings, never the rule.
    SkinController::setLookLock(true);
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QVERIFY(vm.hasLeaveBy());
}

void TstLeaveByViewModel::lookLockOnASeaDayStillHidesTheCue()
{
    SkinController::setLookLock(true);
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QVERIFY(m_fixture.selectPrevDay());
    QCOMPARE(m_fixture.data().dayKind, QStringLiteral("sea"));
    QVERIFY(!vm.hasLeaveBy());
}

void TstLeaveByViewModel::leavingLookLockRestoresTheEngineStrings()
{
    SkinController::setLookLock(true);
    LeaveByViewModel vm(nullptr);
    ITripRepository *repo = wrap(&m_fixture);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(repo);
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:05"));

    SkinController::setLookLock(false);
    vm.setTripRepository(repo);
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:58"));
    QCOMPARE(vm.positionLabel(), QStringLiteral("No fix"));
    QCOMPARE(vm.slackMinutes(), 71);
    QTimer *tick = vm.findChild<QTimer *>();
    QVERIFY(tick);
    QVERIFY(tick->isActive());
}

void TstLeaveByViewModel::lookLockClockLineDropsASpaceWhenAHalfIsEmpty()
{
    // The authored clock is two keys, and a curator may leave either empty.
    // This composition exists only under look-lock now: on the engine path the
    // engine composes the line and there are no halves to join.
    SkinController::setLookLock(true);

    FixtureTrip emptyClock(nullptr);
    const QString clockPath = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-empty-clock.json"));
    QFile clockFile(clockPath);
    QVERIFY(clockFile.open(tpWrite | QIODevice::Truncate));
    clockFile.write(R"({"clockLabel":"","shipTimeLabel":"ship time"})");
    clockFile.close();
    QVERIFY(emptyClock.load(clockPath));

    LeaveByViewModel clockVm(nullptr);
    clockVm.setTripRepository(wrap(&emptyClock));
    QCOMPARE(clockVm.clockLine(), QStringLiteral("ship time"));
    QFile::remove(clockPath);

    FixtureTrip emptyShip(nullptr);
    const QString shipPath = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-empty-ship.json"));
    QFile shipFile(shipPath);
    QVERIFY(shipFile.open(tpWrite | QIODevice::Truncate));
    shipFile.write(R"({"clockLabel":"2:47","shipTimeLabel":""})");
    shipFile.close();
    QVERIFY(emptyShip.load(shipPath));

    LeaveByViewModel shipVm(nullptr);
    shipVm.setTripRepository(wrap(&emptyShip));
    QCOMPARE(shipVm.clockLine(), QStringLiteral("2:47"));
    QFile::remove(shipPath);
}

void TstLeaveByViewModel::lookLockJourneyProgressClamped_data()
{
    QTest::addColumn<double>("raw");
    QTest::addColumn<double>("expected");

    QTest::newRow("below") << -0.2 << 0.0;
    QTest::newRow("zero") << 0.0 << 0.0;
    QTest::newRow("one") << 1.0 << 1.0;
    QTest::newRow("above") << 1.4 << 1.0;
}

void TstLeaveByViewModel::lookLockJourneyProgressClamped()
{
    QFETCH(double, raw);
    QFETCH(double, expected);

    SkinController::setLookLock(true);
    const QJsonObject obj{{QStringLiteral("journeyProgress"), raw}};
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-progress.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(QJsonDocument(obj).toJson());
    f.close();

    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(path));
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    QCOMPARE(vm.journeyProgress(), expected);
    QFile::remove(path);
}

// ---------------------------------------------------------------- Seam K ----

void TstLeaveByViewModel::theTickIsASecondTimerWhenNotLookLocked()
{
    // K8. The tick is presentation timing, which is why tdd-01 6.4.7 now allows
    // it: the clock behind it is injectable and is read in exactly one place.
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QTimer *tick = vm.findChild<QTimer *>();
    QVERIFY(tick);
    QVERIFY(tick->isActive());
    QCOMPARE(tick->interval(), 1000);
}

void TstLeaveByViewModel::aTickThatChangesOnlyTheMinuteEmitsTheClockOnly()
{
    // B13:327. A ticking clock must not repaint the screen. 14:47 -> 14:48
    // moves the clock line and the slack and nothing that is painted.
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    QSignalSpy clock(&vm, &LeaveByViewModel::clockLineChanged);
    QSignalSpy fixture(&vm, &LeaveByViewModel::fixtureChanged);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 48), deviceClock()));

    QCOMPARE(clock.count(), 1);
    QCOMPARE(fixture.count(), 0);
    QCOMPARE(vm.clockLine(), QStringLiteral("2:48 ship time"));
}

void TstLeaveByViewModel::aTickAcrossALadderBoundaryEmitsTheAlertProperties()
{
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(928), deviceClock())); // slack 30, calm
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.borderState(), QStringLiteral("ok"));

    QSignalSpy slack(&vm, &LeaveByViewModel::slackMinutesChanged);
    QSignalSpy color(&vm, &LeaveByViewModel::borderColorChanged);
    QSignalSpy state(&vm, &LeaveByViewModel::borderStateChanged);
    vm.setClock(FixedClock(shipClockAt(929), deviceClock())); // slack 29, warn

    QCOMPARE(slack.count(), 1);
    QCOMPARE(color.count(), 1);
    QCOMPARE(state.count(), 1);
    QCOMPARE(vm.borderState(), QStringLiteral("warn"));
}

void TstLeaveByViewModel::aTickThatChangesNothingEmitsNothing()
{
    // Fired through the real timer, so the wiring itself is proven and not just
    // the injector: same instant in, no signal out.
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    QSignalSpy clock(&vm, &LeaveByViewModel::clockLineChanged);
    QSignalSpy fixture(&vm, &LeaveByViewModel::fixtureChanged);
    QSignalSpy slack(&vm, &LeaveByViewModel::slackMinutesChanged);

    QTimer *tick = vm.findChild<QTimer *>();
    QVERIFY(tick);
    QVERIFY(QMetaObject::invokeMethod(tick, "timeout"));

    QCOMPARE(clock.count(), 0);
    QCOMPARE(fixture.count(), 0);
    QCOMPARE(slack.count(), 0);
}

void TstLeaveByViewModel::clearingTheTestClockRestoresTheWallClock()
{
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.clockLine(), QStringLiteral("2:47 ship time"));

    // Read the wall clock either side of the call: whichever minute the getter
    // landed in, the answer has to be one of the two, and never the injected
    // one. That is race-free without the test owning a second clock body.
    const QDateTime before = QDateTime::currentDateTimeUtc();
    vm.setClock(nullptr);
    const QString actual = vm.clockLine();
    const QDateTime after = QDateTime::currentDateTimeUtc();
    QVERIFY2(actual == shipLineAt(before) || actual == shipLineAt(after),
             qPrintable(actual));
}

void TstLeaveByViewModel::theViewModelHoldsNoChannelNoFileAndNoSettings()
{
    // K2 and tdd-01 6.4.7. The painter reads no environment, names no concrete
    // channel, and owns no file body of its own.
    //
    // The blanket ban on the token "Cache" left here by PR 3 is gone, because
    // PR 5 landed the second amendment to 6.4.7: the ViewModel holds a
    // LeaveByCache by value. Deleting the guard would have been the wrong
    // answer, so it is tighter now instead of absent. What 6.4.7 is actually
    // for is a ViewModel that picks its own path and rolls its own write, and
    // both of those are still banned below: the root is injected by
    // setCacheRoot, the bytes belong to the client store, and the one
    // writable-location read in this file is the composition root's.
    const QString header =
        withoutComments(readSource(QStringLiteral("features/leave-by/LeaveByViewModel.h")));
    const QString body =
        withoutComments(readSource(QStringLiteral("features/leave-by/LeaveByViewModel.cpp")));
    QVERIFY(!header.isEmpty());
    QVERIFY(!body.isEmpty());
    for (const QString &banned : {QStringLiteral("QFile"), QStringLiteral("QSet") + QStringLiteral("tings"),
                                  QStringLiteral("QNetwork"), QStringLiteral("AssetChannel"),
                                  QStringLiteral("ArtworkSession"),
                                  QStringLiteral("ArtworkCache"),
                                  QStringLiteral("DayIdentityCache"),
                                  QStringLiteral("QIODevice"), QStringLiteral("QJsonDocument"),
                                  QStringLiteral("qgetenv")}) {
        QVERIFY2(!header.contains(banned), qPrintable(banned));
        QVERIFY2(!body.contains(banned), qPrintable(banned));
    }
    // Brief 14 K11 makes "is this build pointed at a server" a paint decision.
    // AppConfig is the one reader. This file asks it and does not read the
    // environment itself.
    QCOMPARE(body.count(QStringLiteral("qEnvironmentVariable")), 0);
    QCOMPARE(body.count(QStringLiteral("AppConfig::fromEnvironment().hasUrl()")), 1);
    QVERIFY(!header.contains(QStringLiteral("qEnvironmentVariable")));
    // Exactly one cache, on an injected root. A second one, or a root this
    // class chose for itself, is the shape 6.4.7 exists to stop.
    QVERIFY(header.contains(QStringLiteral("LeaveByCache m_cache")));
    QVERIFY(header.contains(QStringLiteral("void setCacheRoot")));
    QCOMPARE(body.count(QStringLiteral("AppPaths::appData")), 1);
    QVERIFY(!body.contains(QStringLiteral("QStandardPaths")));
    QVERIFY(body.mid(body.indexOf(QStringLiteral("LeaveByViewModel::create")))
                .contains(QStringLiteral("AppPaths")));
    // The engine owns every clock format; a TimeDomain call here would be a
    // formatter in the painter and would need a fourth name on Guard A's list.
    QVERIFY(!body.contains(QStringLiteral("TimeDomain::")));
}

// ---------------------------------------------------------------- Seam L ----

void TstLeaveByViewModel::demoStateSetsBorderState_data()
{
    QTest::addColumn<QString>("state");
    QTest::addColumn<bool>("withFixture");
    QTest::addColumn<QString>("expected");

    QTest::newRow("ok") << "ok" << true << "ok";
    QTest::newRow("warn") << "warn" << true << "warn";
    QTest::newRow("alert") << "alert" << true << "alert";
    QTest::newRow("ok no fixture") << "ok" << false << "ok";
    QTest::newRow("warn no fixture") << "warn" << false << "warn";
    QTest::newRow("alert no fixture") << "alert" << false << "alert";
}

void TstLeaveByViewModel::demoStateSetsBorderState()
{
    // C5. The lever drives the ladder even though the slack is not live, which
    // is the whole point of it: it is how the three states get looked at.
    QFETCH(QString, state);
    QFETCH(bool, withFixture);
    QFETCH(QString, expected);

    LeaveByViewModel vm(nullptr);
    if (withFixture) {
        vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
        vm.setTripRepository(wrap(&m_fixture));
    }
    vm.setDemoState(state);

    QCOMPARE(vm.borderState(), expected);
    QCOMPARE(vm.borderColor(), ladderColor(expected));
}

void TstLeaveByViewModel::demoOffsetShiftsTheSlackAndTheLadder_data()
{
    QTest::addColumn<int>("offset");
    QTest::addColumn<int>("slack");
    QTest::addColumn<QString>("expected");

    // The live slack at 14:47 ship is 71.
    QTest::newRow("no shift") << 0 << 71 << "ok";
    QTest::newRow("ok boundary") << 41 << 30 << "ok";
    QTest::newRow("warn boundary") << 42 << 29 << "warn";
    QTest::newRow("zero boundary") << 71 << 0 << "warn";
    QTest::newRow("alert boundary") << 72 << -1 << "alert";
    QTest::newRow("alert deep") << 200 << -129 << "alert";
}

void TstLeaveByViewModel::demoOffsetShiftsTheSlackAndTheLadder()
{
    QFETCH(int, offset);
    QFETCH(int, slack);
    QFETCH(QString, expected);

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));
    vm.setDemoOffsetMinutes(offset);

    QCOMPARE(vm.slackMinutes(), slack);
    QCOMPARE(vm.borderState(), expected);
    QCOMPARE(vm.borderColor(), ladderColor(expected));
}

void TstLeaveByViewModel::anInactiveDemoKeepsTheStaleLadderCalm()
{
    // K10. The fixture day is not today, so there is no live slack, and a
    // stale slack must never look live however alarming it would have been.
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.slackMinutes(), 0);
    QCOMPARE(vm.borderState(), QStringLiteral("ok"));
    QVERIFY(vm.slackLine().isEmpty());
}

void TstLeaveByViewModel::repeatedOffsetDoesNotEmit()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    vm.setDemoOffsetMinutes(20);

    QSignalSpy spy(&vm, &LeaveByViewModel::borderStateChanged);
    vm.setDemoOffsetMinutes(20);
    QCOMPARE(spy.count(), 0);

    vm.setDemoOffsetMinutes(21);
    QCOMPARE(spy.count(), 1);
}

void TstLeaveByViewModel::unknownDemoStateIsANoOp()
{
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    QSignalSpy spy(&vm, &LeaveByViewModel::borderStateChanged);
    vm.setDemoState(QStringLiteral("sideways"));
    QCOMPARE(spy.count(), 0);
    // Still the engine's live answer, not a demo one.
    QCOMPARE(vm.slackMinutes(), 71);
    QCOMPARE(vm.borderState(), QStringLiteral("ok"));
}

void TstLeaveByViewModel::demoAndClockApiAreNotQml()
{
    LeaveByViewModel vm(nullptr);
    const QMetaObject *meta = vm.metaObject();
    QCOMPARE(meta->indexOfProperty("borderState"), -1);
    QCOMPARE(meta->indexOfProperty("demoOffsetMinutes"), -1);
    QCOMPARE(meta->indexOfMethod("setDemoState(QString)"), -1);
    QCOMPARE(meta->indexOfMethod("clearDemo()"), -1);
    // The clock seam is C++ only for the same reason the demo lever is: QML
    // must not be able to move the clock the whole screen is timed against.
    QCOMPARE(meta->indexOfMethod("setClocksForTest(QDateTime,QDateTime)"), -1);
    QCOMPARE(meta->indexOfMethod("clearClocksForTest()"), -1);
    QCOMPARE(meta->indexOfMethod("setClock(IClock)"), -1);
    QCOMPARE(meta->indexOfMethod("setClock(std::nullptr_t)"), -1);
    QCOMPARE(meta->indexOfMethod("setBufferMinutes(int)"), -1);
    QCOMPARE(meta->indexOfMethod("setMode(QString)"), -1);
}

// -------------------------------------------------- repository wiring ----

void TstLeaveByViewModel::slackChangeNotifiesOnlyTheAlertProperties()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    QSignalSpy slack(&vm, &LeaveByViewModel::slackMinutesChanged);
    QSignalSpy color(&vm, &LeaveByViewModel::borderColorChanged);
    QSignalSpy fixture(&vm, &LeaveByViewModel::fixtureChanged);

    vm.setDemoOffsetMinutes(40);
    QCOMPARE(slack.count(), 1);
    QCOMPARE(color.count(), 1);
    QCOMPARE(fixture.count(), 0);
}

void TstLeaveByViewModel::skinCycleEmitsBorderColorChanged()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    SkinController *skin = SkinController::instance();
    const QString before = skin->skinId();
    QSignalSpy color(&vm, &LeaveByViewModel::borderColorChanged);
    skin->cycle();
    QCOMPARE(color.count(), 1);
    skin->setSkin(before);
}

void TstLeaveByViewModel::setFixtureNotifiesOnce()
{
    LeaveByViewModel vm(nullptr);
    QSignalSpy fixture(&vm, &LeaveByViewModel::fixtureChanged);
    QSignalSpy clock(&vm, &LeaveByViewModel::clockLineChanged);
    QSignalSpy slack(&vm, &LeaveByViewModel::slackMinutesChanged);
    QSignalSpy border(&vm, &LeaveByViewModel::borderStateChanged);
    QSignalSpy color(&vm, &LeaveByViewModel::borderColorChanged);

    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(fixture.count(), 1);
    QCOMPARE(clock.count(), 1);
    QCOMPARE(slack.count(), 1);
    QCOMPARE(border.count(), 1);
    QCOMPARE(color.count(), 1);
}

void TstLeaveByViewModel::leaveByNotifiesWhenAnEngineInputChanges()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:58"));

    QSignalSpy fixture(&vm, &LeaveByViewModel::fixtureChanged);
    QSignalSpy slack(&vm, &LeaveByViewModel::slackMinutesChanged);
    QSignalSpy border(&vm, &LeaveByViewModel::borderStateChanged);

    // An engine input, not a display string: all aboard an hour earlier moves
    // the numeral by an hour. 930 - 32 = 898.
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-leave-trip-changed.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"allAboardHhmm":"15:30"})");
    f.close();
    QVERIFY(m_fixture.load(path));

    QCOMPARE(fixture.count(), 1);
    QCOMPARE(slack.count(), 1);
    QCOMPARE(border.count(), 1);
    QCOMPARE(vm.leaveBy(), QStringLiteral("2:58"));
    QFile::remove(path);
}

void TstLeaveByViewModel::setFixtureDisconnectsTheOldFixture()
{
    FixtureTrip other(nullptr);
    QVERIFY(other.load(QStringLiteral(TP_FIXTURE_JSON)));

    LeaveByViewModel leaveBy(nullptr);
    leaveBy.setTripRepository(wrap(&m_fixture));
    leaveBy.setTripRepository(wrap(&other));

    QSignalSpy leaveByFixture(&leaveBy, &LeaveByViewModel::fixtureChanged);

    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-old-leave.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"allAboardHhmm":"15:30"})");
    f.close();

    QVERIFY(m_fixture.load(path));
    QCOMPARE(leaveByFixture.count(), 0);

    QVERIFY(other.load(path));
    QCOMPARE(leaveByFixture.count(), 1);
    QFile::remove(path);
}

void TstLeaveByViewModel::fixtureBannerReadsTheLabel()
{
    LeaveByViewModel leaveBy(nullptr);
    leaveBy.setTripRepository(wrap(&m_fixture));
    QCOMPARE(leaveBy.fixtureBanner(), QStringLiteral("design fixture - not sync"));
}

void TstLeaveByViewModel::leaveByChromeStringsAreComposed()
{
    LeaveByViewModel vm(nullptr);
    QCOMPARE(vm.liveLine(), QStringLiteral("Live \u00B7 works without signal"));
    QCOMPARE(vm.pageTitle(), QStringLiteral("Time to start back"));
    QCOMPARE(vm.leaveByLabel(), QStringLiteral("LEAVE BY"));
    QCOMPARE(vm.standbyTitle(), QStringLiteral("Port agent \u00B7 on standby"));
    QCOMPARE(vm.standbyMeta(), QStringLiteral("Shown if you fall behind"));
    QCOMPARE(vm.backLabel(), QStringLiteral("Back"));
}

void TstLeaveByViewModel::groupRowsExposeBehindAndDotColor()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QAbstractItemModel *model = vm.groupRows();
    QVERIFY(model);
    const QHash<int, QByteArray> roles = model->roleNames();
    QVERIFY(roles.values().contains("behind"));
    QVERIFY(roles.values().contains("dotColor"));
    const int behindRole = roles.key("behind");
    const int colorRole = roles.key("dotColor");
    const SkinTokens &tokens = SkinController::instance()->tokens();
    QCOMPARE(model->data(model->index(0, 0), behindRole).toBool(), false);
    QCOMPARE(model->data(model->index(1, 0), behindRole).toBool(), true);
    QCOMPARE(model->data(model->index(0, 0), colorRole).value<QColor>(), tokens.navy);
    QCOMPARE(model->data(model->index(1, 0), colorRole).value<QColor>(), tokens.warn);
    QCOMPARE(model->data(model->index(0, 0), roles.key("line")).toString(),
             QStringLiteral("Kelby \u00B7 near you"));
    QVERIFY(!model->data(QModelIndex(), Qt::DisplayRole).isValid());
    QCOMPARE(model->rowCount(model->index(0, 0)), 0);

    QStandardItemModel other;
    other.appendRow(new QStandardItem(QStringLiteral("x")));
    QVERIFY(!model->data(other.index(0, 0), behindRole).isValid());
}

void TstLeaveByViewModel::groupRowAlertIsBehind()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-alert-dot.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    // Brief 14 K19 made the day fields load-bearing here: a card with no
    // leave-by paints no rows at all, so this fixture has to be a real port day
    // before it can say anything about a dot colour.
    f.write(R"({"date":"2026-09-28","dayKind":"port","portTitle":"Halifax, Canada",)"
            R"("allAboardHhmm":"16:30","segmentTimeOffsetMin":-180,)"
            R"("groupRows":[{"dot":"alert","line":"Late"},{"dot":"ok","line":"On time"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    qunsetenv("TP_URL");
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&fixture));
    QVERIFY(vm.hasLeaveBy());
    QAbstractItemModel *model = vm.groupRows();
    const QHash<int, QByteArray> roles = model->roleNames();
    const SkinTokens &tokens = SkinController::instance()->tokens();
    QCOMPARE(model->data(model->index(0, 0), roles.key("behind")).toBool(), true);
    QCOMPARE(model->data(model->index(0, 0), roles.key("dotColor")).value<QColor>(), tokens.warn);
    QCOMPARE(model->data(model->index(1, 0), roles.key("behind")).toBool(), false);
    QCOMPARE(model->data(model->index(1, 0), roles.key("dotColor")).value<QColor>(), tokens.navy);
    QFile::remove(path);
}

void TstLeaveByViewModel::singletonFactoryWiresTheFixture()
{
    QQmlEngine engine;
    LeaveByViewModel *leaveBy = LeaveByViewModel::create(&engine, nullptr);
    QVERIFY(leaveBy);
    QCOMPARE(leaveBy->leaveBy(), QStringLiteral("3:58"));
    delete leaveBy;
}

void TstLeaveByViewModel::seaDayHidesTheCueAndLiveRestoresHalifax()
{
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(m_fixture.data().date, QDate(2026, 9, 28));
    QVERIFY(vm.hasLeaveBy());
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:58"));

    // Sydney is a port the pack knows, with no canonical all-aboard on the
    // fixture: the cue hides and the reason names the missing half.
    m_fixture.selectNextDay();
    QCOMPARE(m_fixture.data().portTitle, QStringLiteral("Sydney NS, Canada"));
    QVERIFY(!vm.hasLeaveBy());
    QVERIFY(vm.leaveBy().isEmpty());
    QCOMPARE(vm.unavailableReason(), QStringLiteral("all aboard time unknown"));

    m_fixture.selectLiveDay();
    QCOMPARE(m_fixture.data().date, QDate(2026, 9, 28));
    QVERIFY(vm.hasLeaveBy());
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:58"));
}


static ITripRepository *processFixture()
{
    return FixtureRepository::instance();
}

void TstLeaveByViewModel::createWithNoAttachHookServesTheFixture()
{
    SessionInstall::clear();
    QQmlEngine engine;
    LeaveByViewModel *leaveBy = LeaveByViewModel::create(&engine, nullptr);
    QVERIFY(leaveBy);
    QCOMPARE(leaveBy->tripRepository(), processFixture());
    QCOMPARE(leaveBy->leaveBy(), QStringLiteral("3:58"));
    delete leaveBy;
}

void TstLeaveByViewModel::aLiveRowDrivesTheEngineWithNoBranchOnSource()
{
    // K24. A live row carrying all_aboard and segment_time_offset_min reaches the
    // engine through the same DayRow the fixture uses. The ViewModel never asks
    // source(); this case asks it only to prove the row really is a live one.
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&live);

    QCOMPARE(live.source(), Source::Live);
    QVERIFY(vm.hasLeaveBy());
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:58"));
    QCOMPARE(vm.clockLine(), QStringLiteral("2:47 ship time"));
    QVERIFY(vm.unavailableReason().isEmpty());
}

void TstLeaveByViewModel::aLiveDayWithoutAnAllAboardNamesTheMissingHalf()
{
    // The production truth until migration 013 reaches :8091. A live day whose
    // all_aboard column does not exist yet paints the honest reason, never a
    // stale fixture numeral.
    FakeTripRepository live;
    live.setSource(Source::Live);
    DayRow row = halifaxRow();
    row.allAboardMin.reset();
    live.setVisibleRow(row);

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&live);

    QVERIFY(!vm.hasLeaveBy());
    QVERIFY(vm.leaveBy().isEmpty());
    QCOMPARE(vm.unavailableReason(), QStringLiteral("all aboard time unknown"));
    QVERIFY(vm.leaveByMeta().isEmpty());
}

// ----------------------------------------------------------------- Seam 4 ---

namespace {

/// One raw `checkins` row, spelled the way the wire spells it. Built here
/// rather than through a channel on purpose: the feed setter is
/// channel-independent, so this whole seam is testable with no transport.
QJsonObject checkin(const QString &author, const QString &name,
                    const QString &status, int minutesAgo,
                    const QString &id = QStringLiteral("c1"))
{
    const QDateTime created = shipClockAt(14 * 60 + 47).addSecs(-60 * minutesAgo);
    QJsonObject user;
    user.insert(QStringLiteral("display_name"), name);
    QJsonObject expand;
    expand.insert(QStringLiteral("created_by"), user);

    QJsonObject row;
    row.insert(QStringLiteral("id"), id);
    row.insert(QStringLiteral("created_by"), author);
    row.insert(QStringLiteral("status"), status);
    row.insert(QStringLiteral("created"),
               created.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"))
                   + QStringLiteral("Z"));
    row.insert(QStringLiteral("expand"), expand);
    return row;
}

QJsonObject slack(QJsonObject row, int minutes)
{
    row.insert(QStringLiteral("slack_minutes"), minutes);
    return row;
}

QStringList paintedLines(LeaveByViewModel &vm)
{
    QAbstractItemModel *model = vm.groupRows();
    const int lineRole = model->roleNames().key("line");
    QStringList out;
    for (int i = 0; i < model->rowCount(); ++i)
        out.append(model->data(model->index(i, 0), lineRole).toString());
    return out;
}

int wordsIn(const QString &text)
{
    return text.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts).size();
}

} // namespace

void TstLeaveByViewModel::noFeedAndNoUrlKeepsTheFixtureRows()
{
    // K11, rung 2. Today's behaviour, preserved: an unconfigured build is a
    // design fixture, and the authored rows are what the look-lock plates show.
    qunsetenv("TP_URL");
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(vm.groupRows()->rowCount(), 2);
    QVERIFY(vm.hasGroup());
    QCOMPARE(vm.groupTitle(), QStringLiteral("YOUR GROUP"));
}

void TstLeaveByViewModel::aConfiguredUrlWithNoFeedPaintsNoGroupRows()
{
    // K11, rung 2 the other way. A build pointed at a server is not a mockup,
    // so the authored names must not stand in for people who have not shared.
    qputenv("TP_URL", "http://group-feed.test");
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(vm.groupRows()->rowCount(), 0);
    QVERIFY(!vm.hasGroup());
    qunsetenv("TP_URL");
}

void TstLeaveByViewModel::aFeedThatHasNotListedPaintsNoGroupRows()
{
    // K11, rung 3. `listed` unknown is not `listed` false and is certainly not
    // a fixture: a channel that has not answered yet knows nothing, and the
    // card says nothing rather than saying something authored.
    qunsetenv("TP_URL");
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.groupRows()->rowCount(), 2);

    GroupFeed feed;
    feed.listedKnown = false;
    vm.setGroupFeed(feed);

    QCOMPARE(vm.groupRows()->rowCount(), 0);
    QVERIFY(!vm.hasGroup());
}

void TstLeaveByViewModel::aListedFeedPaintsComposedLinesAndNeverTheFixture()
{
    // K11, rung 5. Once a list has come back the card is composed, and the
    // authored "Kelby - near you" can never return: it is not in the feed, and
    // the feed is the only thing the composer reads.
    qunsetenv("TP_URL");
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setSelfUserId(QStringLiteral("u-self"));
    vm.setTripRepository(wrap(&m_fixture));

    GroupFeed feed;
    feed.listedKnown = true;
    feed.listed = true;
    feed.items = {slack(checkin(QStringLiteral("u-self"), QStringLiteral("Kelby"),
                                QStringLiteral("heading_back"), 1, QStringLiteral("c1")),
                        40),
                  slack(checkin(QStringLiteral("u-jill"), QStringLiteral("Jill"),
                                QStringLiteral("still_out"), 2, QStringLiteral("c2")),
                        20)};
    vm.setGroupFeed(feed);

    const QStringList lines = paintedLines(vm);
    QCOMPARE(lines,
             QStringList({QStringLiteral("Jill - still ashore"),
                          QStringLiteral("You - heading back")}));
    for (const QString &line : lines) {
        QVERIFY2(!line.contains(QStringLiteral("near you")), qPrintable(line));
        QVERIFY2(!line.contains(QStringLiteral("Kelby")), qPrintable(line));
    }
    QVERIFY(vm.hasGroup());
}

void TstLeaveByViewModel::aListedButEmptyFeedHidesTheWholeCard()
{
    // K17. Nobody has shared, so there is no card at all - not a heading over
    // an empty space, which reads as a failure rather than as a choice.
    qunsetenv("TP_URL");
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    GroupFeed feed;
    feed.listedKnown = true;
    feed.listed = true;
    vm.setGroupFeed(feed);

    QCOMPARE(vm.groupRows()->rowCount(), 0);
    QVERIFY(!vm.hasGroup());
    QVERIFY(vm.groupTitle().isEmpty());
}

void TstLeaveByViewModel::aStoredLineInTheFeedIsNeverPainted()
{
    // K23. The cache holds raw rows. A `line` key that reached it from anywhere
    // is a string nobody reviewed, and the composer is the only author here.
    qunsetenv("TP_URL");
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    QJsonObject planted = slack(checkin(QStringLiteral("u-jill"), QStringLiteral("Jill"),
                                        QStringLiteral("at_pier"), 1),
                                60);
    planted.insert(QStringLiteral("line"), QStringLiteral("Jill - near you"));

    GroupFeed feed;
    feed.listedKnown = true;
    feed.listed = true;
    feed.items = {planted};
    vm.setGroupFeed(feed);

    QCOMPARE(paintedLines(vm), QStringList({QStringLiteral("Jill - at the pier")}));
}

void TstLeaveByViewModel::theFeedSortsTightestSlackFirst()
{
    // K18, through the ViewModel rather than only through the composer: the
    // order QML sees is the order the card is read in.
    qunsetenv("TP_URL");
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    GroupFeed feed;
    feed.listedKnown = true;
    feed.listed = true;
    feed.items = {slack(checkin(QStringLiteral("u-a"), QStringLiteral("Alex"),
                                QStringLiteral("still_out"), 1, QStringLiteral("ca")),
                        40),
                  slack(checkin(QStringLiteral("u-b"), QStringLiteral("Bea"),
                                QStringLiteral("still_out"), 1, QStringLiteral("cb")),
                        10)};
    vm.setGroupFeed(feed);

    QCOMPARE(paintedLines(vm),
             QStringList({QStringLiteral("Bea - still ashore"),
                          QStringLiteral("Alex - still ashore")}));
    const int behindRole = vm.groupRows()->roleNames().key("behind");
    QCOMPARE(vm.groupRows()->data(vm.groupRows()->index(0, 0), behindRole).toBool(), true);
    QCOMPARE(vm.groupRows()->data(vm.groupRows()->index(1, 0), behindRole).toBool(), false);
}

void TstLeaveByViewModel::aDayWithNoLeaveByPaintsNoGroupRows()
{
    // K19. No leave-by, no group: a card that ranked people against a deadline
    // the ship does not have that day would be ranking them against nothing.
    // The visible day still carries the authored rows, so this proves the rule
    // rather than passing on an empty list.
    qunsetenv("TP_URL");
    DayRow row = halifaxRow();
    row.portName = QStringLiteral("Nowhere");
    FakeTripRepository repo;
    repo.setVisible(m_fixture.data());
    repo.setVisibleRow(row);

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&repo);

    QVERIFY(!m_fixture.data().groupRows.isEmpty());
    QVERIFY(!vm.hasLeaveBy());
    QCOMPARE(vm.groupRows()->rowCount(), 0);
    QVERIFY(!vm.hasGroup());
}

void TstLeaveByViewModel::shareWithNoChannelCanOnlyRefuse()
{
    // K25. A tap never does nothing. With no channel wired there is nowhere for
    // the row to go, and the screen says so instead of appearing to have sent.
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));
    QVERIFY(vm.shareRefusalLine().isEmpty());

    QSignalSpy refused(&vm, &LeaveByViewModel::shareRefusalLineChanged);
    vm.shareStatus(QStringLiteral("heading_back"));

    QCOMPARE(vm.shareRefusalLine(), QStringLiteral("Sharing is off here."));
    QCOMPARE(refused.count(), 1);
}

void TstLeaveByViewModel::anUnknownStatusRefusesWithTheFirstLine()
{
    // A verb outside K7's enum has nowhere legal to go either, so it lands on
    // the same first row of the refusal table rather than on a silent return.
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    vm.shareStatus(QStringLiteral("wandering"));

    QCOMPARE(vm.shareRefusalLine(), LeaveByViewModel::shareRefusalLines().first());
    QCOMPARE(vm.shareRefusalLine(), QStringLiteral("Sharing is off here."));
}

void TstLeaveByViewModel::everyRefusalLineIsAConstantOfFourOrFiveWords()
{
    // K25. All five, spelled once, short enough to read at a gangway.
    const QStringList lines = LeaveByViewModel::shareRefusalLines();
    QCOMPARE(lines.size(), 5);
    const QList<int> expected{4, 4, 5, 4, 4};
    for (int i = 0; i < lines.size(); ++i)
        QCOMPARE(wordsIn(lines.at(i)), expected.at(i));
    QCOMPARE(lines.at(0), QStringLiteral("Sharing is off here."));
    QCOMPARE(lines.at(1), QStringLiteral("This login cannot share."));
    QCOMPARE(lines.at(2), QStringLiteral("No day to share yet."));
    QCOMPARE(lines.at(3), QStringLiteral("Queued until you reconnect."));
    QCOMPARE(lines.at(4), QStringLiteral("The server refused that."));
}

void TstLeaveByViewModel::theFourShareLabelsAreFrozen()
{
    // K17, K22. Four new slots, nine words, and they are the +9 the hero-chrome
    // pin moves by in this same commit.
    LeaveByViewModel vm(nullptr);
    QCOMPARE(vm.shareHeadingBackLabel(), QStringLiteral("Heading back"));
    QCOMPARE(vm.shareAtPierLabel(), QStringLiteral("At the pier"));
    QCOMPARE(vm.shareStillOutLabel(), QStringLiteral("Still out"));
    QCOMPARE(vm.shareStopLabel(), QStringLiteral("Stop sharing"));
    QCOMPARE(wordsIn(vm.shareHeadingBackLabel()), 2);
    QCOMPARE(wordsIn(vm.shareAtPierLabel()), 3);
    QCOMPARE(wordsIn(vm.shareStillOutLabel()), 2);
    QCOMPARE(wordsIn(vm.shareStopLabel()), 2);
}

void TstLeaveByViewModel::theScreenHidesTheCardAndPaintsTheShareRow()
{
    // The two visibility rules, read off the screen: the card is gone when
    // there is nothing in it, and the share row follows the leave-by cue, so a
    // sea day offers no tap at all.
    const QString screen = readSource(QStringLiteral("features/leave-by/qml/LeaveByScreen.qml"));
    QVERIFY(!screen.isEmpty());
    QVERIFY(screen.contains(QStringLiteral("visible: LeaveBy.hasGroup")));
    QVERIFY(screen.contains(QStringLiteral("visible: LeaveBy.hasLeaveBy")));
    QVERIFY(screen.contains(QStringLiteral("LeaveBy.shareRefusalLine")));
    QVERIFY(screen.contains(QStringLiteral("LeaveBy.shareStatus(")));
}

void TstLeaveByViewModel::theFeedArrivesThroughTheRepositorySeam()
{
    // Brief 14 K15. The ViewModel names no channel and asks no transport for
    // anything: whoever holds the channel answers groupFeed() on the one seam
    // ViewModels already depend on, and the card composes from that.
    qputenv("TP_URL", "http://group-seam.test");
    FakeTripRepository repo;
    repo.setVisible(m_fixture.data());
    repo.setVisibleRow(halifaxRow());

    GroupFeed feed;
    feed.listedKnown = true;
    feed.listed = true;
    feed.selfUserId = QStringLiteral("u-self");
    feed.items = {slack(checkin(QStringLiteral("u-self"), QStringLiteral("Kelby"),
                                QStringLiteral("at_pier"), 1, QStringLiteral("c1")),
                        60),
                  slack(checkin(QStringLiteral("u-jill"), QStringLiteral("Jill"),
                                QStringLiteral("still_out"), 2, QStringLiteral("c2")),
                        15)};
    repo.setGroupFeed(feed);

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&repo);

    // K13 rides the feed: the repository knows which login listed it, so the
    // reader's own row is the one that says You without a second setter.
    QCOMPARE(paintedLines(vm),
             QStringList({QStringLiteral("Jill - still ashore"),
                          QStringLiteral("You - at the pier")}));
    QVERIFY(vm.hasGroup());
    qunsetenv("TP_URL");
}

void TstLeaveByViewModel::aRepositoryWithNoGroupChannelLeavesTheFixtureRungAlone()
{
    // K11 rung 2, unchanged by the live half. A repository with no group channel
    // answers "there is no feed" rather than "nobody has shared", so an
    // unconfigured build still paints the authored look-lock rows.
    qunsetenv("TP_URL");
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    QVERIFY(!wrap(&m_fixture)->groupFeed().has_value());
    QCOMPARE(vm.groupRows()->rowCount(), 2);
}

void TstLeaveByViewModel::shareAsTheServiceLoginSaysTheLoginCannotShare()
{
    // K16, K25 row 2. The artwork worker is a member of the scope, so the
    // server would take the row; the client refuses first, and says so.
    FakeTripRepository repo;
    repo.setVisible(m_fixture.data());
    repo.setVisibleRow(halifaxRow());
    repo.setNextShareOutcome(QStringLiteral("denied"));

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&repo);
    vm.shareStatus(QStringLiteral("heading_back"));

    QCOMPARE(vm.shareRefusalLine(), QStringLiteral("This login cannot share."));
    QCOMPARE(repo.shareCalls, 1);
}

void TstLeaveByViewModel::shareWithNoResolvedDaySaysThereIsNoDayYet()
{
    // K25 row 3. Nothing legal to file the row against, so the tap is refused
    // rather than posted at whatever day happened to be nearest.
    FakeTripRepository repo;
    repo.setVisible(m_fixture.data());
    repo.setVisibleRow(halifaxRow());
    repo.setNextShareOutcome(QStringLiteral("no-day"));

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&repo);
    vm.shareStatus(QStringLiteral("at_pier"));

    QCOMPARE(vm.shareRefusalLine(), QStringLiteral("No day to share yet."));
}

void TstLeaveByViewModel::aQueuedShareSaysItIsWaitingForSignal()
{
    FakeTripRepository repo;
    repo.setVisible(m_fixture.data());
    repo.setVisibleRow(halifaxRow());
    repo.setNextShareOutcome(QStringLiteral("queued"));

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&repo);
    QSignalSpy refused(&vm, &LeaveByViewModel::shareRefusalLineChanged);
    vm.shareStatus(QStringLiteral("still_out"));

    QCOMPARE(vm.shareRefusalLine(), QStringLiteral("Queued until you reconnect."));
    QCOMPARE(refused.count(), 1);
}

void TstLeaveByViewModel::aRefusedShareSaysTheServerSaidNo()
{
    // The settled outcome arrives on the repository's own signal, a tick after
    // the tap, so this is the path that proves the line is not only the
    // immediate answer.
    FakeTripRepository repo;
    repo.setVisible(m_fixture.data());
    repo.setVisibleRow(halifaxRow());
    repo.setNextShareOutcome(QStringLiteral("queued"));

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&repo);
    vm.shareStatus(QStringLiteral("heading_back"));
    QCOMPARE(vm.shareRefusalLine(), QStringLiteral("Queued until you reconnect."));

    repo.settleShare(QStringLiteral("refused"));
    QCOMPARE(vm.shareRefusalLine(), QStringLiteral("The server refused that."));
}

void TstLeaveByViewModel::aSettledShareClearsTheLine()
{
    // A tap that landed says nothing at all. The row it created is the feedback.
    FakeTripRepository repo;
    repo.setVisible(m_fixture.data());
    repo.setVisibleRow(halifaxRow());
    repo.setNextShareOutcome(QStringLiteral("queued"));

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&repo);
    vm.shareStatus(QStringLiteral("heading_back"));
    QVERIFY(!vm.shareRefusalLine().isEmpty());

    repo.settleShare(QStringLiteral("sent"));
    QVERIFY(vm.shareRefusalLine().isEmpty());
}

void TstLeaveByViewModel::theTapCarriesTheTapTimeSlackAndNothingElse()
{
    // K1, K8. A copy of the number already on this screen goes with the verb,
    // and nothing else does - there is no position to send and no way to send
    // one. A day with no leave-by answer sends the verb alone.
    FakeTripRepository repo;
    repo.setVisible(m_fixture.data());
    repo.setVisibleRow(halifaxRow());
    repo.setNextShareOutcome(QStringLiteral("queued"));

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&repo);
    vm.shareStatus(QStringLiteral("heading_back"));

    QCOMPARE(repo.lastShareStatus, QStringLiteral("heading_back"));
    QVERIFY(repo.lastShareSlack.has_value());
    QCOMPARE(repo.lastShareSlack.value(), vm.slackMinutes());

    DayRow sea = halifaxRow();
    sea.kind = QStringLiteral("sea");
    FakeTripRepository seaRepo;
    seaRepo.setVisible(m_fixture.data());
    seaRepo.setVisibleRow(sea);
    seaRepo.setNextShareOutcome(QStringLiteral("queued"));
    LeaveByViewModel seaVm(nullptr);
    seaVm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    seaVm.setTripRepository(&seaRepo);
    seaVm.shareStatus(QStringLiteral("still_out"));

    QVERIFY(!seaVm.hasLeaveBy());
    QVERIFY(!seaRepo.lastShareSlack.has_value());
}

void TstLeaveByViewModel::leaveByReadsFakeRepository()
{
    FakeTripRepository fake;
    fake.setVisible(m_fixture.data());
    fake.setDays(m_fixture.days());

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(QDateTime(QDate(2026, 9, 28), QTime(17, 47), QTimeZone::UTC), QDateTime(QDate(2026, 9, 28), QTime(11, 5), QTimeZone::UTC)));
    vm.setTripRepository(&fake);
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:58"));
    QCOMPARE(vm.slackMinutes(), 71);
    QCOMPARE(vm.clockLine(), QStringLiteral("2:47 ship time"));
    QVERIFY(vm.hasLeaveBy());
}

void TstLeaveByViewModel::leaveByCreateWiresFixtureRepository()
{
    QQmlEngine engine;
    LeaveByViewModel *leaveBy = LeaveByViewModel::create(&engine, nullptr);
    QVERIFY(leaveBy);
    QCOMPARE(leaveBy->leaveBy(), QStringLiteral("3:58"));
    delete leaveBy;
}

void TstLeaveByViewModel::aLiveComputeWritesAndAFixtureComputeDoesNot()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&live);
    QVERIFY(vm.hasLeaveBy());

    LeaveByCache cache(tmp.path());
    LeaveBySnapshot backSnap;
    LeaveByInputs backIn;
    QVERIFY(cache.read(QDate(2026, 9, 28), &backSnap, &backIn));
    QCOMPARE(backSnap.leaveByText, vm.leaveBy());
    QVERIFY(backIn.allAboardMin.has_value());
    QCOMPARE(*backIn.allAboardMin, 990);

    QTemporaryDir fixtureRoot;
    QVERIFY(fixtureRoot.isValid());
    FakeTripRepository fixture;
    fixture.setVisibleRow(halifaxRow());
    QCOMPARE(fixture.source(), Source::Fixture);

    LeaveByViewModel fixtureVm(nullptr);
    fixtureVm.setCacheRoot(fixtureRoot.path());
    fixtureVm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    fixtureVm.setTripRepository(&fixture);
    QVERIFY(fixtureVm.hasLeaveBy());
    QCOMPARE(entriesIn(fixtureRoot.path()), QStringList{});
}

void TstLeaveByViewModel::anUnchangedInputsHashDoesNotWriteAgain()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&live);

    const QString path = LeaveByCache(tmp.path()).filePath();
    QVERIFY(QFileInfo::exists(path));
    QVERIFY(markAnswers(path));

    vm.setClock(FixedClock(shipClockAt(14 * 60 + 48), deviceClock()));
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 49), deviceClock()));
    QVERIFY(markSurvives(path));
}

void TstLeaveByViewModel::changedInputsWriteAgain()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&live);

    const QString path = LeaveByCache(tmp.path()).filePath();
    QVERIFY(markAnswers(path));

    vm.setBufferMinutes(45);
    QVERIFY(!markSurvives(path));

    LeaveByCache cache(tmp.path());
    LeaveBySnapshot backSnap;
    LeaveByInputs backIn;
    QVERIFY(cache.read(QDate(2026, 9, 28), &backSnap, &backIn));
    QCOMPARE(backIn.bufferMin, 45);
    QCOMPARE(backSnap.leaveByText, vm.leaveBy());
}

void TstLeaveByViewModel::aDemoActiveComputeWritesNothing()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setDemoOffsetMinutes(200);
    vm.setTripRepository(&live);

    QCOMPARE(vm.borderState(), QStringLiteral("alert"));
    QCOMPARE(entriesIn(tmp.path()), QStringList{});
}

void TstLeaveByViewModel::aLookLockedPaintWritesNothing()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    SkinController::setLookLock(true);
    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&live);

    QCOMPARE(entriesIn(tmp.path()), QStringList{});
}

void TstLeaveByViewModel::aViewModelWithNoCacheRootTouchesNoFile()
{
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&live);
    QVERIFY(vm.hasLeaveBy());
    QVERIFY(!QFileInfo::exists(QStringLiteral("2026-09-28.json")));
}

void TstLeaveByViewModel::aQuietRepositoryRepaintsFromTheCache()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&live);
    const QString painted = vm.leaveBy();
    QVERIFY(!painted.isEmpty());

    DayRow quiet = halifaxRow();
    quiet.allAboardMin.reset();
    live.setVisibleRow(quiet);
    live.setState(SyncState::Offline);
    live.emitChanged();

    QVERIFY(vm.hasLeaveBy());
    QCOMPARE(vm.leaveBy(), painted);
    QVERIFY(vm.unavailableReason().isEmpty());
    QCOMPARE(live.state(), SyncState::Offline);
}

void TstLeaveByViewModel::aSeaDayDoesNotReadHalifaxsFile()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&live);
    QVERIFY(QFileInfo::exists(LeaveByCache(tmp.path()).filePath()));

    DayRow sea;
    sea.date = QDate(2026, 9, 30);
    sea.kind = QStringLiteral("sea");
    sea.portName = QStringLiteral("Atlantic crossing");
    sea.segmentTimeOffsetMin = -180;
    live.setVisibleRow(sea);
    live.emitChanged();

    QVERIFY(!vm.hasLeaveBy());
    QVERIFY(vm.leaveBy().isEmpty());
    QVERIFY(vm.unavailableReason().isEmpty());
    QVERIFY(vm.leaveByMeta().isEmpty());
}

void TstLeaveByViewModel::anInFlightRefreshDoesNotClearThePaintedLastGood()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    LeaveByViewModel vm(nullptr);
    vm.setCacheRoot(tmp.path());
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&live);
    const QString painted = vm.leaveBy();

    DayRow inFlight = halifaxRow();
    inFlight.allAboardMin.reset();
    live.setVisibleRow(inFlight);
    live.setState(SyncState::Checking);
    live.refresh();
    QCOMPARE(vm.leaveBy(), painted);

    live.setVisibleRow(halifaxRow());
    live.setState(SyncState::Ready);
    live.refresh();
    QCOMPARE(vm.leaveBy(), painted);
    QVERIFY(vm.hasLeaveBy());
}

void TstLeaveByViewModel::alarmStateIsNotScheduledUnderLookLockAndDemo()
{
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    FakePlatform platform;
    LeaveByViewModel vm(nullptr);
    vm.setNotifierPlatform(&platform);
    vm.setClock(FixedClock(shipClockAt(8 * 60), deviceClock()));
    vm.setTripRepository(&live);
    const int scheduled = platform.calls.size();
    QVERIFY(scheduled > 0);
    QCOMPARE(vm.alarmState(), QStringLiteral("on"));

    FakePlatform demoPlatform;
    LeaveByViewModel demo(nullptr);
    demo.setNotifierPlatform(&demoPlatform);
    demo.setDemoOffsetMinutes(600);
    demo.setClock(FixedClock(shipClockAt(8 * 60), deviceClock()));
    demo.setTripRepository(&live);
    QCOMPARE(demo.alarmState(), QStringLiteral("not-scheduled"));
    QCOMPARE(demoPlatform.calls.size(), 0);
    QCOMPARE(platform.calls.size(), scheduled);

    FakePlatform lookLockPlatform;
    SkinController::setLookLock(true);
    LeaveByViewModel locked(nullptr);
    locked.setNotifierPlatform(&lookLockPlatform);
    locked.setClock(FixedClock(shipClockAt(8 * 60), deviceClock()));
    locked.setTripRepository(&live);
    QCOMPARE(locked.alarmState(), QStringLiteral("not-scheduled"));
    QCOMPARE(lookLockPlatform.calls.size(), 0);
    SkinController::setLookLock(false);

    FakePlatform augustPlatform;
    LeaveByViewModel august(nullptr);
    august.setNotifierPlatform(&augustPlatform);
    august.setClock(FixedClock(shipClockAt(8 * 60, QDate(2026, 8, 24)), deviceClock()));
    august.setTripRepository(&live);
    QCOMPARE(august.alarmState(), QStringLiteral("not-scheduled"));
    QCOMPARE(augustPlatform.calls.size(), 0);

    LeaveByViewModel desktop(nullptr);
    desktop.setClock(FixedClock(shipClockAt(8 * 60), deviceClock()));
    desktop.setTripRepository(&live);
    QCOMPARE(desktop.alarmState(), QStringLiteral("not-scheduled"));
}

void TstLeaveByViewModel::aDeniedPermissionStillPaintsTheCountdown()
{
    FakeTripRepository live;
    live.setSource(Source::Live);
    live.setVisibleRow(halifaxRow());

    FakePlatform platform;
    platform.setPermitted(false);
    LeaveByViewModel vm(nullptr);
    vm.setNotifierPlatform(&platform);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&live);

    QCOMPARE(vm.alarmState(), QStringLiteral("off-no-permission"));
    QCOMPARE(platform.calls.size(), 0);
    QVERIFY(vm.hasLeaveBy());
    QCOMPARE(vm.leaveBy(), QStringLiteral("3:58"));
    QCOMPARE(vm.slackMinutes(), 71);
    QCOMPARE(vm.borderState(), QStringLiteral("ok"));

    platform.setPermitted(true);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 48), deviceClock()));
    QCOMPARE(vm.alarmState(), QStringLiteral("on"));
}

// ------------------------------------------------ Seam N: advisory, fix, demo

namespace {

/// A device fix the test places by hand; the production source is Qt Positioning.
class PlacedFix : public LocationSource
{
public:
    std::optional<CaptureCoords> coords() const override { return m_coords; }
    double accuracyM() const override { return 10.0; }
    QString placeName() const override { return QString(); }
    void place(double lat, double lon) { m_coords = CaptureCoords{lat, lon}; }
    void lose() { m_coords.reset(); }

private:
    std::optional<CaptureCoords> m_coords;
};

/// Tonight's ship-clock step: Halifax today, the next port day one offset on.
FakeTripRepository &withNextDayOffset(FakeTripRepository &repo, int nextOffsetMin)
{
    DayRow today = halifaxRow();
    DayRow tomorrow = halifaxRow();
    tomorrow.date = today.date.addDays(1);
    tomorrow.segmentTimeOffsetMin = nextOffsetMin;
    repo.setVisibleRow(today);
    repo.setDayRows({today, tomorrow});
    return repo;
}

} // namespace

void TstLeaveByViewModel::theClockChangeAdvisoryIsEmptyWithoutARepository()
{
    LeaveByViewModel vm(nullptr);
    QVERIFY(vm.clockChangeAdvisory().isEmpty());
}

void TstLeaveByViewModel::theClockChangeAdvisoryNamesTonightsChange()
{
    FakeTripRepository repo;
    withNextDayOffset(repo, -240);
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    QCOMPARE(vm.clockChangeAdvisory(), QStringLiteral("Clocks fall back 1 hour tonight at 02:00"));

    FakeTripRepository forward;
    withNextDayOffset(forward, -120);
    LeaveByViewModel other(nullptr);
    other.setTripRepository(&forward);
    QCOMPARE(other.clockChangeAdvisory(), QStringLiteral("Clocks spring forward 1 hour tonight"));
}

void TstLeaveByViewModel::theClockChangeAdvisoryIsEmptyWhenTheClockHolds()
{
    FakeTripRepository repo;
    withNextDayOffset(repo, -180);
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    QVERIFY(vm.clockChangeAdvisory().isEmpty());
}

void TstLeaveByViewModel::theClockChangeAdvisoryIsHiddenUnderLookLock()
{
    FakeTripRepository repo;
    withNextDayOffset(repo, -240);
    LeaveByViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    SkinController::setLookLock(true);
    QVERIFY(vm.clockChangeAdvisory().isEmpty());
    SkinController::setLookLock(false);
    QVERIFY(!vm.clockChangeAdvisory().isEmpty());
}

void TstLeaveByViewModel::aFixAndAPortCoordinateReplaceTheCuratedLocationSentence()
{
    PlacedFix fix;
    fix.place(44.70, -63.60); // a few km from Halifax
    LeaveByViewModel::setProductionLocation(&fix);
    FakeTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisibleRow(halifaxRow());
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&repo);

    const QString live = vm.liveDistanceComparison();
    LeaveByViewModel::setProductionLocation(nullptr);
    QVERIFY(!live.isEmpty());
    QCOMPARE(vm.locationMeta(), live);
}

void TstLeaveByViewModel::noFixNoPortOrLookLockLeavesTheCuratedLocationSentence()
{
    PlacedFix fix;
    LeaveByViewModel::setProductionLocation(&fix);
    FakeTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisibleRow(halifaxRow());
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(&repo);

    // No fix yet: the curated sentence stands.
    QVERIFY(vm.liveDistanceComparison().isEmpty());

    // A fix, but the visible day is a sea day with no port name.
    fix.place(44.70, -63.60);
    DayRow sea = halifaxRow();
    sea.portName.clear();
    repo.setVisibleRow(sea);
    vm.setTripRepository(&repo);
    QVERIFY(vm.liveDistanceComparison().isEmpty());

    // A fix and a port no pack knows.
    DayRow unknown = halifaxRow();
    unknown.portName = QStringLiteral("Nowhereville");
    repo.setVisibleRow(unknown);
    vm.setTripRepository(&repo);
    QVERIFY(vm.liveDistanceComparison().isEmpty());

    // A fix and a known port, but the look is locked.
    repo.setVisibleRow(halifaxRow());
    vm.setTripRepository(&repo);
    QVERIFY(!vm.liveDistanceComparison().isEmpty());
    SkinController::setLookLock(true);
    QVERIFY(vm.liveDistanceComparison().isEmpty());
    SkinController::setLookLock(false);

    // With no repository there is no day to measure to.
    LeaveByViewModel bare(nullptr);
    QVERIFY(bare.liveDistanceComparison().isEmpty());
    LeaveByViewModel::setProductionLocation(nullptr);
}

void TstLeaveByViewModel::sharingWithoutARepositoryNamesTheMissingChannel()
{
    LeaveByViewModel vm(nullptr);
    QSignalSpy spy(&vm, &LeaveByViewModel::shareRefusalLineChanged);
    vm.shareStatus(QStringLiteral("on my way"));
    QCOMPARE(vm.shareRefusalLine(), LeaveByViewModel::shareRefusalLines().value(0));
    QVERIFY(!vm.shareRefusalLine().isEmpty());
    QCOMPARE(spy.count(), 1);
}

void TstLeaveByViewModel::clearDemoReturnsTheLiveSlackAndSaysSo()
{
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));

    QSignalSpy spy(&vm, &LeaveByViewModel::demoOffsetMinutesChanged);
    vm.clearDemo(); // nothing armed: nothing to announce
    QCOMPARE(spy.count(), 0);

    vm.setDemoOffsetMinutes(72);
    QCOMPARE(vm.slackMinutes(), -1);
    spy.clear();
    vm.clearDemo();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(vm.demoOffsetMinutes(), 0);
    QCOMPARE(vm.slackMinutes(), 71);
    QCOMPARE(vm.borderState(), QStringLiteral("ok"));
}

// The launch flags and the settings preview ride process statics, so this is the
// last case in the file: whatever it arms is left armed.
void TstLeaveByViewModel::theArmedLaunchFlagsLandWhenARepositoryIsAttached()
{
    LeaveByViewModel::armDemoState(QStringLiteral("sideways")); // not a band: ignored
    LeaveByViewModel::armDemoState(QStringLiteral("warn"));
    LeaveByViewModel::armDemoOffset(5);
    {
        LeaveByViewModel vm(nullptr);
        vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
        vm.setTripRepository(wrap(&m_fixture));
        // The band lands first and the minute offset lands on top of it.
        QCOMPARE(vm.demoOffsetMinutes(), 5);
    }

    LeaveByViewModel::onSettingsDemoPreview(QStringLiteral("sideways")); // ignored
    LeaveByViewModel::onSettingsDemoPreview(QStringLiteral("alert"));
    LeaveByViewModel vm(nullptr);
    vm.setClock(FixedClock(shipClockAt(14 * 60 + 47), deviceClock()));
    vm.setTripRepository(wrap(&m_fixture));
    // The preview band replaced the launch minute offset.
    QCOMPARE(vm.borderState(), QStringLiteral("alert"));
    QCOMPARE(vm.slackMinutes(), -1);
}

QTEST_MAIN(TstLeaveByViewModel)
#include "tst_leave_by_view_model.moc"

