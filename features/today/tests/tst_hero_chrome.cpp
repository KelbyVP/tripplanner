// Hero resolve through Today.heroSource, and at-rest chrome word pins.
#include "TpNoModalDialogs.h"
#include "TpWriteFile.h"

#include <QtTest>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QTime>
#include <QTimeZone>

#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "TodayViewModel.h"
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
    void todayPaintsTheSharedChip();
    void todayHoldsNoChipBodyOfItsOwn();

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

    const int todayChrome = wordCount(today.journalLine())
        + wordCount(today.dateLabel())
        + wordCount(today.ashoreRange())
        + wordCount(today.stampPlace())
        + wordCount(today.stampRegion())
        + wordCount(today.stampDate());
    QCOMPARE(todayChrome, 18);
    const int captionWords = wordCount(today.postcardCaption());
    QVERIFY(captionWords >= 4 && captionWords <= 6);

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

void TstHeroChrome::todayPaintsTheSharedChip()
{
    FakeTripRepository repo;
    repo.setSource(Source::LastGood);
    repo.setVisible(liveHalifax());
    repo.setState(SyncState::Failed);

    TodayViewModel today(nullptr);
    today.setTripRepository(&repo);

    const QString expected =
        SyncChip::compose(repo.state(), repo.occasionState(), repo.pending().size());
    QVERIFY(!expected.isEmpty());
    QCOMPARE(today.syncChip(), expected);

    TodayViewModel bareToday(nullptr);
    QVERIFY(bareToday.syncChip().isEmpty());
}

void TstHeroChrome::todayHoldsNoChipBodyOfItsOwn()
{
    const QString relative = QStringLiteral("/features/today/TodayViewModel.cpp");
    QFile source(QStringLiteral(TP_REPO_ROOT) + relative);
    QVERIFY2(source.open(QIODevice::ReadOnly | QIODevice::Text), qPrintable(relative));
    const QString body = QString::fromUtf8(source.readAll());
    QVERIFY2(!body.contains(QStringLiteral("0x26C5")), qPrintable(relative));
    QVERIFY2(!body.contains(QStringLiteral("0x26A0")), qPrintable(relative));
    QVERIFY2(body.contains(QStringLiteral("SyncChip::compose")), qPrintable(relative));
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
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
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
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"artworkKey":"missing-key","dayKind":"port"})");
    f.close();
    QVERIFY(fixture.load(path));
    const QString emptyMan = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-empty-man.json"));
    QFile man(emptyMan);
    QVERIFY(man.open(tpWrite | QIODevice::Truncate));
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
    QVERIFY(ef.open(tpWrite | QIODevice::Truncate));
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
    QVERIFY(df.open(tpWrite | QIODevice::Truncate));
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
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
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
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"artworkKey":"day4-halifax"})");
    f.close();
    QVERIFY(fixture.load(fx));

    const QString man = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-bad-man.json"));
    QFile mf(man);
    QVERIFY(mf.open(tpWrite | QIODevice::Truncate));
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
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"artworkKey":"ghost","dayKind":"port"})");
    f.close();
    QVERIFY(fixture.load(fx));

    const QString man = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-ghost-man.json"));
    QFile mf(man);
    QVERIFY(mf.open(tpWrite | QIODevice::Truncate));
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
