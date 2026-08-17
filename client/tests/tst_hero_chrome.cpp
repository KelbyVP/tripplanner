// Hero resolve through Today.heroSource, and at-rest chrome word pins.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>

#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "ITripRepository.h"
#include "TodayViewModel.h"
#include "LeaveByViewModel.h"
#include "fake/FakeTripRepository.h"

#include <memory>
#include <vector>

class TstHeroChrome : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void chromeWordCountPinsTheBoundStrings();
    void liveSourceJournalIsSevenTokensAndChipSilent();
    void lastGoodSourcePaintsAVisibleChip();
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
        + wordCount(leaveBy.backLabel());
    QCOMPARE(leaveByWords, 64);

    QCOMPARE(wordCount(today.fixtureBanner()), 5);
    QVERIFY(today.syncChip().isEmpty());
}

void TstHeroChrome::liveSourceJournalIsSevenTokensAndChipSilent()
{
    FakeTripRepository fake;
    TripData day;
    day.date = QDate(2026, 9, 28);
    day.shipShortName = QStringLiteral("Norwegian Escape");
    day.dayNumber = 3;
    day.dayCount = 17;
    day.portTitle = QStringLiteral("Halifax, Canada");
    day.label.clear();
    fake.setVisible(day);
    fake.setSource(Source::Live);
    fake.setState(SyncState::Ready);

    TodayViewModel today(nullptr);
    today.setTripRepository(&fake);
    QCOMPARE(wordCount(today.journalLine()), 7);
    QCOMPARE(wordCount(today.fixtureBanner()), 0);
    QVERIFY(today.syncChip().isEmpty());
}

void TstHeroChrome::lastGoodSourcePaintsAVisibleChip()
{
    FakeTripRepository fake;
    TripData day;
    day.date = QDate(2026, 9, 28);
    day.shipShortName = QStringLiteral("Norwegian Escape");
    day.dayNumber = 3;
    day.dayCount = 17;
    day.portTitle = QStringLiteral("Halifax, Canada");
    day.label.clear();
    fake.setVisible(day);
    fake.setSource(Source::LastGood);
    fake.setState(SyncState::Offline);

    TodayViewModel today(nullptr);
    today.setTripRepository(&fake);
    QCOMPARE(wordCount(today.journalLine()), 7);
    QCOMPARE(wordCount(today.fixtureBanner()), 0);
    QCOMPARE(today.syncChip(), QStringLiteral("Offline"));
    QCOMPARE(wordCount(today.syncChip()), 1);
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
