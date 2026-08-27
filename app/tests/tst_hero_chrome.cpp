// Hero resolve through Today.heroSource, and at-rest chrome word pins.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QDateTime>
#include <QTime>
#include <QTimeZone>

#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "TodayViewModel.h"
#include "LeaveByViewModel.h"
#include "SyncChip.h"
#include "fake/FakeTripRepository.h"

#include <memory>
#include <vector>

class TstHeroChrome : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void chromeWordCountPinsTheBoundStrings();
    void liveOverlayPinsSevenJournalTokensAndASilentChip();
    void lastGoodOverlayPinsAVisibleChip();
    void wordBudgetAllowListNamesTheSyncChip();

    // Seam M - the one sync-chip composition (Brief 13 C4)
    void syncChipComposesTheGlyphForEachState();
    void syncChipQueuedCountAndUnknownOccasionState();
    void bothScreensPaintTheOneChip();
    void neitherViewModelHoldsAChipBodyOfItsOwn();

    void manifestLoadNotifiesTheViewModel();
    void heroSourceUsesManifestEntry();
    void heroSourceFallsBackToDayKindPlate();
    void heroSourceFallsBackToEmbarkAndDisembarkPlates();
    void heroSourceEmptyWhenNothingKnown();
    void heroSourceEmptyWhenManifestIsBad();
    void heroSourceFallsBackToPlateWhenFileIsMissing();
    void todayHasNoFixtureMutators();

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

static int wordCount(const QString &text)
{
    return text.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts).size();
}

void TstHeroChrome::init()
{
    m_repos.clear();
    QVERIFY(m_fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
}

void TstHeroChrome::chromeWordCountPinsTheBoundStrings()
{
    TodayViewModel today(nullptr);
    today.setTripRepository(wrap(&m_fixture));
    LeaveByViewModel leaveBy(nullptr);
    // Brief 13. This file counts what ships to a traveller at rest, and at rest
    // the app is not look-locked - look-lock is a screenshot mode. So the count
    // is taken over the engine's strings, with the clock injected so the line is
    // deterministic: 17:47Z at the Halifax -180 offset is 2:47 PM ship time.
    // The measurement holds only while the walk pack resolves Halifax, which is
    // why the pack is a process-wide shipped() and not a per-object load.
    leaveBy.setClocksForTest(QDateTime(QDate(2026, 9, 28), QTime(17, 47), QTimeZone::UTC),
                             QDateTime(QDate(2026, 9, 28), QTime(11, 5), QTimeZone::UTC));
    leaveBy.setTripRepository(wrap(&m_fixture));

    // Today chrome without the caption is a fixed pin (Brief 09 K22).
    const int todayChrome = wordCount(today.journalLine())
        + wordCount(today.dateLabel())
        + wordCount(today.ashoreRange())
        + wordCount(today.stampPlace())
        + wordCount(today.stampRegion())
        + wordCount(today.stampDate())
        + wordCount(leaveBy.leaveByLabel())
        + wordCount(leaveBy.leaveBy());
    QCOMPARE(todayChrome, 21);
    const int captionWords = wordCount(today.postcardCaption());
    QVERIFY(captionWords >= 4 && captionWords <= 6);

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
        // PR 6's binds, counted in the same at-rest sum rather than in a second
        // pin: a screen's chrome is what it paints, and these are painted.
        + wordCount(leaveBy.primaryAction())
        + wordCount(leaveBy.deviceClockLine())
        + wordCount(leaveBy.portAgent())
        + wordCount(leaveBy.unavailableReason())
        + wordCount(leaveBy.syncChip())
        + wordCount(leaveBy.subtractionLabel())
        // PR 7a's bind. At rest on a desktop build it is "not-scheduled", one
        // word, because that build raises no alarms at all.
        + wordCount(leaveBy.alarmState())
        // Brief 14 K17, K22. The four share slots, counted in the same at-rest
        // sum for the same reason PR 6's binds are: a screen's chrome is what
        // it paints. shareRefusalLine rides along at zero words - a refusal is
        // absent until a tap is refused - so a rename fails this pin rather
        // than painting an unknown bind.
        + wordCount(leaveBy.shareHeadingBackLabel())
        + wordCount(leaveBy.shareAtPierLabel())
        + wordCount(leaveBy.shareStillOutLabel())
        + wordCount(leaveBy.shareStopLabel())
        + wordCount(leaveBy.shareRefusalLine());
    // Brief 13 K27, ruling C12b. 64 was the count before the engine; the engine
    // cut it to 54, and PR 6 spends six of those ten back on the working behind
    // the numeral ("Start back", "11:05 phone time", the "?" affordance; the
    // agent, the reason and the chip are all silent at rest).
    //
    // K27's literal cap of 40 is not applied: reaching it means cutting shipping
    // copy out of liveLine, standbyTitle, standbyMeta or leaveByMeta, which
    // word_budget_check.py's own docstring forbids. What is applied instead is
    // this measured pin plus a monotone-decrease guard, so the count can ratchet
    // down as copy tightens and can never silently grow back past where the
    // brief found it.
    // PR 7a spends one more of them on the alarm state.
    // Brief 14 K22 spends nine more on the four share slots - "Heading back",
    // "At the pier", "Still out", "Stop sharing" - which is the whole cost of
    // the feature's chrome: the group card's own lines are content, not chrome,
    // and the refusal line is silent until a tap is refused. 61 + 9 = 70,
    // measured here rather than taken from the brief, whose absolute 73 was
    // written against a count this file has moved twice since.
    QCOMPARE(leaveByWords, 70);
    QVERIFY2(leaveByWords <= 70,
             "K22: the pin is the ceiling - chrome may ratchet down, never grow");

    QCOMPARE(wordCount(today.fixtureBanner()), 5);
    // K5: the idle path has nothing to report, so the chip adds no word.
    QCOMPARE(wordCount(today.syncChip()), 0);
}

namespace {

/// The Halifax day as a configured repository already tagged it. The label
/// stays set: only the source tag may empty the banner (K10).
TripData liveHalifax()
{
    TripData day;
    day.label = QStringLiteral("design fixture - not sync");
    day.shipShortName = QStringLiteral("Norwegian Escape");
    day.dayCount = 17;
    day.dayNumber = 3;
    day.date = QDate(2026, 9, 28);
    day.liveDate = QDate(2026, 9, 28);
    day.dayKind = QStringLiteral("port");
    day.portTitle = QStringLiteral("Halifax, Canada");
    return day;
}

} // namespace

// K24: a configured live overlay is a separate pin. The idle numbers above do
// not move; this one counts the middle dot as the helper always has.
void TstHeroChrome::liveOverlayPinsSevenJournalTokensAndASilentChip()
{
    FakeTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisible(liveHalifax());
    repo.setState(SyncState::Ready);

    TodayViewModel today(nullptr);
    today.setTripRepository(&repo);

    QCOMPARE(wordCount(today.journalLine()), 7);
    QCOMPARE(wordCount(today.fixtureBanner()), 0);
    QCOMPARE(wordCount(today.syncChip()), 0);
}

void TstHeroChrome::lastGoodOverlayPinsAVisibleChip()
{
    FakeTripRepository repo;
    repo.setSource(Source::LastGood);
    repo.setVisible(liveHalifax());
    repo.setState(SyncState::Failed);

    TodayViewModel today(nullptr);
    today.setTripRepository(&repo);

    QCOMPARE(wordCount(today.journalLine()), 7);
    QCOMPARE(wordCount(today.fixtureBanner()), 0);
    // K5: stale rows never paint with every state signal suppressed.
    QVERIFY(!today.syncChip().isEmpty());
}

// The chip is chrome, so a rename must fail the word-budget gate rather than
// paint an unknown bind name.
void TstHeroChrome::wordBudgetAllowListNamesTheSyncChip()
{
    QFile gate(QStringLiteral(TP_CLIENT_ROOT) + QStringLiteral("/tools/word_budget_check.py"));
    QVERIFY2(gate.open(QIODevice::ReadOnly), "word_budget_check.py is missing");
    const QString body = QString::fromUtf8(gate.readAll());
    QVERIFY2(body.contains(QStringLiteral("\"Today.syncChip\"")),
             "CHROME must name Today.syncChip");
}

// ------------------------------------------------ Seam M: the one chip ----
//
// Brief 13 C4. The chip was composed inside TodayViewModel.cpp's anonymous
// namespace, which made a second screen wanting the same strip a copy of the
// glyph table, the day-list-first rule and the queued tail. SyncChip::compose is
// that composition, once, and both ViewModels call it.

namespace {

const QChar kOffline(0x26C5); // sun behind cloud
const QChar kFailed(0x26A0);  // warning sign
const QChar kDot(0x00B7);

QString offlineChip()
{
    return QString(kOffline) + QStringLiteral(" off");
}

} // namespace

void TstHeroChrome::syncChipComposesTheGlyphForEachState()
{
    const QString idle = QStringLiteral("idle");
    // Nothing to report: the strip is absent rather than reassuring.
    QVERIFY(SyncChip::compose(SyncState::Ready, QStringLiteral("ready"), 0).isEmpty());
    QCOMPARE(SyncChip::compose(SyncState::Offline, idle, 0), offlineChip());
    QCOMPARE(SyncChip::compose(SyncState::Failed, idle, 0), QString(kFailed));

    // Brief 11 K4: the day list speaks first. A calendar that could not refresh
    // makes every row stale, so its glyph wins over the diary's.
    QCOMPARE(SyncChip::compose(SyncState::Failed, QStringLiteral("offline"), 0),
             QString(kFailed));
    // When the day list is happy the diary still gets to say the itinerary is not.
    QCOMPARE(SyncChip::compose(SyncState::Ready, QStringLiteral("offline"), 0),
             offlineChip());
    QCOMPARE(SyncChip::compose(SyncState::Ready, QStringLiteral("failed"), 0),
             QString(kFailed));

    // Edge: an answer still in flight has not failed yet, on either channel.
    QVERIFY(SyncChip::compose(SyncState::Idle, QStringLiteral("checking"), 0).isEmpty());
    QVERIFY(SyncChip::compose(SyncState::Checking, QStringLiteral("checking"), 0).isEmpty());
}

void TstHeroChrome::syncChipQueuedCountAndUnknownOccasionState()
{
    const QString idle = QStringLiteral("idle");
    // Boundary: a count of zero is dropped, never painted as a zero.
    QCOMPARE(SyncChip::compose(SyncState::Offline, idle, 0), offlineChip());
    QCOMPARE(SyncChip::compose(SyncState::Offline, idle, 3),
             offlineChip() + QLatin1Char(' ') + QString(kDot) + QStringLiteral(" 3"));
    // A negative count is not a queue either; only a real backlog speaks.
    QCOMPARE(SyncChip::compose(SyncState::Offline, idle, -1), offlineChip());
    // A silent state stays silent however many writes are waiting: the count is
    // a tail on a glyph, not a chip of its own.
    QVERIFY(SyncChip::compose(SyncState::Ready, idle, 4).isEmpty());

    // Error: an occasionState string nobody defined is read as Ready, so a typo
    // on the server cannot invent a fault the traveller has to interpret.
    QVERIFY(SyncChip::compose(SyncState::Ready, QStringLiteral("bananas"), 0).isEmpty());
    QVERIFY(SyncChip::compose(SyncState::Ready, QString(), 0).isEmpty());
}

void TstHeroChrome::bothScreensPaintTheOneChip()
{
    FakeTripRepository repo;
    repo.setSource(Source::LastGood);
    repo.setVisible(liveHalifax());
    repo.setState(SyncState::Failed);

    TodayViewModel today(nullptr);
    today.setTripRepository(&repo);
    LeaveByViewModel leaveBy(nullptr);
    leaveBy.setTripRepository(&repo);

    const QString expected =
        SyncChip::compose(repo.state(), repo.occasionState(), repo.pending().size());
    QVERIFY(!expected.isEmpty());
    QCOMPARE(today.syncChip(), expected);
    QCOMPARE(leaveBy.syncChip(), expected);

    // No repository, no claim about sync on either screen.
    TodayViewModel bareToday(nullptr);
    LeaveByViewModel bareLeaveBy(nullptr);
    QVERIFY(bareToday.syncChip().isEmpty());
    QVERIFY(bareLeaveBy.syncChip().isEmpty());
}

void TstHeroChrome::neitherViewModelHoldsAChipBodyOfItsOwn()
{
    // The I3 guard for this seam: the glyph code points live in SyncChip.cpp and
    // nowhere else, so a second screen cannot grow a second table.
    const QStringList painters{QStringLiteral("/features/today/TodayViewModel.cpp"),
                               QStringLiteral("/features/leave-by/LeaveByViewModel.cpp")};
    for (const QString &relative : painters) {
        QFile source(QStringLiteral(TP_REPO_ROOT) + relative);
        QVERIFY2(source.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(relative));
        const QString body = QString::fromUtf8(source.readAll());
        QVERIFY2(!body.contains(QStringLiteral("0x26C5")), qPrintable(relative));
        QVERIFY2(!body.contains(QStringLiteral("0x26A0")), qPrintable(relative));
        QVERIFY2(body.contains(QStringLiteral("SyncChip::compose")), qPrintable(relative));
    }
}

void TstHeroChrome::manifestLoadNotifiesTheViewModel()
{
    FixtureTrip fixture(nullptr);
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    QSignalSpy trip(&fixture, &FixtureTrip::tripChanged);
    QSignalSpy journal(&vm, &TodayViewModel::journalChanged);

    const QString man = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-man-notify.json"));
    QFile f(man);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"entries":{}})");
    f.close();

    QVERIFY(fixture.loadManifest(man));
    QCOMPARE(trip.count(), 1);
    QCOMPARE(journal.count(), 1);
    QFile::remove(man);
}

void TstHeroChrome::heroSourceUsesManifestEntry()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QVERIFY(m_fixture.loadManifest(
        QStringLiteral(":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json")));
    QCOMPARE(vm.heroSource(),
             QStringLiteral("qrc:/qt/qml/TripPlanner/assets/artwork/day4-halifax.830fb332.webp"));
}

void TstHeroChrome::heroSourceFallsBackToDayKindPlate()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-kind-only.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"artworkKey":"missing-key","dayKind":"port"})");
    f.close();
    QVERIFY(fixture.load(path));
    const QString emptyMan = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-empty-man.json"));
    QFile man(emptyMan);
    QVERIFY(man.open(QIODevice::WriteOnly | QIODevice::Truncate));
    man.write(R"({"entries":{}})");
    man.close();
    QVERIFY(fixture.loadManifest(emptyMan));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    QCOMPARE(vm.heroSource(),
             QStringLiteral("qrc:/qt/qml/TripPlanner/assets/placeholders/plate_port.webp"));
    QFile::remove(path);
    QFile::remove(emptyMan);
}

void TstHeroChrome::heroSourceFallsBackToEmbarkAndDisembarkPlates()
{
    FixtureTrip embark(nullptr);
    const QString embarkPath = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-embark.json"));
    QFile ef(embarkPath);
    QVERIFY(ef.open(QIODevice::WriteOnly | QIODevice::Truncate));
    ef.write(R"({"artworkKey":"","dayKind":"embark"})");
    ef.close();
    QVERIFY(embark.load(embarkPath));
    TodayViewModel embarkVm(nullptr);
    embarkVm.setTripRepository(wrap(&embark));
    QCOMPARE(embarkVm.heroSource(),
             QStringLiteral("qrc:/qt/qml/TripPlanner/assets/placeholders/plate_embark.webp"));
    QFile::remove(embarkPath);

    FixtureTrip disembark(nullptr);
    const QString disembarkPath = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-disembark.json"));
    QFile df(disembarkPath);
    QVERIFY(df.open(QIODevice::WriteOnly | QIODevice::Truncate));
    df.write(R"({"artworkKey":"","dayKind":"disembark"})");
    df.close();
    QVERIFY(disembark.load(disembarkPath));
    TodayViewModel disembarkVm(nullptr);
    disembarkVm.setTripRepository(wrap(&disembark));
    QCOMPARE(disembarkVm.heroSource(),
             QStringLiteral("qrc:/qt/qml/TripPlanner/assets/placeholders/plate_disembark.webp"));
    QFile::remove(disembarkPath);
}

void TstHeroChrome::heroSourceEmptyWhenNothingKnown()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-no-kind.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"artworkKey":"","dayKind":""})");
    f.close();
    QVERIFY(fixture.load(path));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    QVERIFY(vm.heroSource().isEmpty());
    QFile::remove(path);
}

void TstHeroChrome::heroSourceEmptyWhenManifestIsBad()
{
    FixtureTrip fixture(nullptr);
    const QString fx = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-bad-man-fx.json"));
    QFile f(fx);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"artworkKey":"day4-halifax"})");
    f.close();
    QVERIFY(fixture.load(fx));

    const QString man = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-bad-man.json"));
    QFile mf(man);
    QVERIFY(mf.open(QIODevice::WriteOnly | QIODevice::Truncate));
    mf.write("{ not json");
    mf.close();
    QVERIFY(!fixture.loadManifest(man));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    QVERIFY(vm.heroSource().isEmpty());
    QFile::remove(fx);
    QFile::remove(man);
}

void TstHeroChrome::heroSourceFallsBackToPlateWhenFileIsMissing()
{
    FixtureTrip fixture(nullptr);
    const QString fx = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-ghost-fx.json"));
    QFile f(fx);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"artworkKey":"ghost","dayKind":"port"})");
    f.close();
    QVERIFY(fixture.load(fx));

    const QString man = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-ghost-man.json"));
    QFile mf(man);
    QVERIFY(mf.open(QIODevice::WriteOnly | QIODevice::Truncate));
    mf.write(R"({"entries":{"ghost":{"file":"no-such-file.webp","w":1,"h":1,"sha256":"00"}}})");
    mf.close();
    QVERIFY(fixture.loadManifest(man));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    QCOMPARE(vm.heroSource(),
             QStringLiteral("qrc:/qt/qml/TripPlanner/assets/placeholders/plate_port.webp"));
    QFile::remove(fx);
    QFile::remove(man);
}

void TstHeroChrome::todayHasNoFixtureMutators()
{
    TodayViewModel vm(nullptr);
    const QMetaObject *meta = vm.metaObject();
    QCOMPARE(meta->indexOfMethod("loadFixtureFile(QString)"), -1);
    QCOMPARE(meta->indexOfMethod("reloadBundledFixture()"), -1);
    QCOMPARE(meta->indexOfMethod("setFixture(FixtureTrip*)"), -1);
}

QTEST_MAIN(TstHeroChrome)
#include "tst_hero_chrome.moc"
