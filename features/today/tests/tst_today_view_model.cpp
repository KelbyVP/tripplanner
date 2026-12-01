// TodayViewModel: the fixture-to-Today seam.
#include "TpNoModalDialogs.h"
#include "TpSegmentScript.h"
#include "TpWriteFile.h"
#include "TpPropertySweep.h"

#include <QtTest>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QSet>
#include <QStandardItemModel>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QUrl>
#include <QUrlQuery>
#include <QRegularExpression>

#include "fake/FakeTripRepository.h"

#include "ArtworkCache.h"
#include "ArtworkEnsure.h"
#include "AssetChannel.h"
#include "ArtworkPipelineLog.h"
#include "ArtworkSession.h"
#include "CheckinDescriptor.h"
#include "DayIdentityDescriptor.h"
#include "DayTripRepository.h"
#include "OccasionDescriptor.h"
#include "OccasionMapper.h"
#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "TodayViewModel.h"
#include "DayEventStore.h"
#include "SkinController.h"
#include "capture/CaptureController.h"
#include "capture/CaptureSources.h"
#include "support/FakeCaptureSources.h"
#include "capture/DayBinder.h"
#include "capture/LibraryScanner.h"
#include "capture/ScanSession.h"
#include "capture/ScanState.h"
#include "fake/FakeArtworkTransport.h"
#include "fake/FakeCaptureIndex.h"
#include "fake/FakeLibraryScanner.h"
#include "fake/FakePhotoPicker.h"
#include "fake/FakePlatformServices.h"
#include "fake/FakeTripRepository.h"

#include <memory>
#include <vector>

class TstTodayViewModel : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void todayReadsFixture();
    void syncFaultFollowsTheRepository();
    void todayReadsEveryProperty();
    void selectDateMovesTheRepository();
    void selectDateMissLeavesTheDay();
    void dateLabelComesFromTheFixture();
    void journalLineNamesTheShipAndTheDay();
    void stampReadsThePortAndTheVoyageDate();
    void stampDropsTheRegionWhenThePortHasNone();
    void postcardCaptionIsTheNote();
    void postcardCaptionPrefersBundleText();
    void postcardCaptionPrefersChannelCache();
    void captionChannelEnsurePollAndEnv();
    void captionPasswordComesFromAssetChannel();
    void ashoreRangeComesFromTheFixture();
    void selectionDrivesTheDetailText();
    void selectionFallsBackToTheNoteLine();
    void selectionOutOfRangeReadsEmpty();
    void detailHeroSourceUsesPlateWhenNoCache();
    void detailHeroSourcePrefersOccasionCache();
    void detailHeroSourceEmptyWhenNothingSelected();
    void detailHeroSourceEmptyOnLiveChannelWhenCacheEmpty();
    void detailHeroSourceUsesBundledArtworkKey();
    void selectingOccasionWithIdCallsEnsure();
    void selectingOccasionWithoutIdDoesNotNetwork();
    void selectingOccasionWithoutIdLooksUpWhenLive();
    void selectingOccasionWithoutUrlStillEnsures();
    void detailHeroSourceWithoutDayIdUsesPlate();
    void detailHeroSourceParsesTimeWhenStartMissing();
    void detailHeroSourceUsesChannelDayId();
    void detailHeroSourceUsesPrefetchedLabel();
    void detailHeroSourceIgnoresOtherLabelAtSameIndex();
    void pollTimerRunsWhenOccasionPollingAndHeroReady();
    void repeatedSelectionDoesNotEmit();
    void selectionClampsWhenListShrinks();
    void selectionResetsWhenListEmpties();
    void pagingResetsSelectedOccasionWhenNewDayStillHasTheIndex();
    void todayWithoutFixtureIsEmpty();
    void occasionModelCarriesNamedRoles();
    void occasionModelCarriesTheDiaryRoles();
    void occasionModelRejectsBadIndexAndRole();
    void occasionModelRejectsStaleIndexAfterReset();
    void occasionModelCountsNoChildRows();
    void pollTimeoutNoChannelIsQuiet();
    void pollTimeoutWhileRequestingTicks();
    void pollTimeoutWhenReadyPrefetches();
    void todayNotifiesWhenAttachedFixtureChanges();
    void setFixtureDisconnectsTheOldFixture();
    void fixtureBannerReadsTheLabel();
    void todayCloseLabelIsComposed();
    void todayPushesCaptureDayStampFromVisibleDay();
    void todayPushesEmptyDayStampWithoutADay();
    void takeDoesNotCallArtworkTransport();
    void takeAfterUnwireUsesStubDeviceId();
    void singletonFactoryWiresTheFixture();
    void pagingThroughFixtureUpdatesThePage();
    void pagerPropertiesFollowFixtureTrip();
    void stampReadsAtlanticCrossingOnOctoberFifth();
    void hasAshoreRangeIsTrueOnHalifax();
    void hasAshoreRangeIsFalseAfterSelectPrevDay();
    void hasAshoreRangeIsFalseWithoutFixture();

    // Brief 23 PR 1 / K4. The ashore chip binds Today.isLandDay and the
    // emergency sheet opens pre-targeted on Today.portName.
    void isLandDayIsTrueOnAPortDay();
    void isLandDayIsFalseOnASeaDay();
    void isLandDayIsFalseWithoutADay();
    void portNameReadsTheVisiblePort();
    void landDayAndPortNameFollowTheDayFlip();
    void isLandDayIsTrueOnTheHalifaxFixtureDay();
    void isLandDayIsFalseOnASeaDayAndPortNameIsEmpty();
    void isLandDayFollowsTheDayFlip();

    void heroSourcePrefersCacheFile();
    void heroSourceUsesBundleWhenCacheEmpty();
    void heroSourceUsesPlateWhenNoCacheAndNoBundle();
    void heroSourceEmptyWhenNothingKnown();
    void heroSourceStaysOnBundleWhileRequesting();
    void heroSourceFallsBackWhenChannelFailed();
    void heroSourceEmptyOnLiveChannelWhenCacheEmpty();
    void heroSourceEmptyWhenTpUrlSetAndCacheEmpty();

    void portDayWithBaseUrlInvokesEnsurePostcard();
    void emptyUrlMakesZeroTransportCalls();
    void heroSourcePrefersChannelCachedFileUrl();
    void todayHeroLogIncludesFilePathWhenReady();
    void artworkStateForwardsChannelState();

    void createWithoutAttachHasNoSession();
    void theSessionRunsAFifthChannelOnTheOneTransport();
    void envEmailOverrideStaysIdleWhenUrlAndPasswordUnset();
    void configureFromEnvironmentCopiesUrlAndPassword();
    void maybeEnsurePostcardReadsPasswordFromEnv();
    void pollTimerDrivesSecondListGet();
    void emptyPasswordStaysIdleWithBaseUrl();
    void createHeroSourceNeverUsesRemoteUrl();

    void selectNextDayReEnsuresNewPortTitle();
    void selectPrevDayToSeaEnsuresDistinctKey();
    void attachEnsuresEveryPortDayAndLeavesHalifaxVisible();
    void attachEnsuresUniqueLocationsIncludingSea();
    void attachPrefetchRunsInlineAndQueuesNothing();
    void prefetchWalksADuplicateDateOnce();
    void detailHeroSourceFallsBackWhenTheArtworkKeyIsUnknown();
    void staleSelectionIndexMakesNoOccasionRequest();
    void todayHeroLogKeepsTheLastPathWhenTheCacheFileVanishes();
    void attachPutsEachDayDateInLookup();
    void seaDayHeroDoesNotKeepPreviousPort();
    void pollReadyPrefetchesOtherDays();
    void pollTimerReadyPrefetchesOtherDays();
    void pollTimerClearedChannelDoesNotCrash();
    void heroSourceRejectsRemoteAndMissingCache();
    void heroSourceStripsAFileUrlQtCannotMap();
    void heroSourceAcceptsBareLocalPath();
    void duplicateSettersDoNotRetrigger();
    void skinChangeRefreshesOccasionColors();

    // Brief 10 PR 4 seam 5: Today over a fake ITripRepository. No case here
    // builds a channel, a transport, or a cache file.
    void liveSourceNamesTheShipEmptiesTheBannerAndKeepsTheChipSilent();
    void lastGoodSourcePaintsTheOfflineChipOverTheSameRows();
    void sourceNoneFallsBackToTheFixtureAndPaintsSyncFailed();
    void fixtureSourceKeepsTheBannerAndASilentChip();
    void checkingSourceStaysSilentWhileTheFetchRuns();
    void notifyAllStartsNoRefreshOnTheRepository();
    void swipeNextWalksTheRepositoryAndStartsNoRefreshOrHttp();
    void occasionListFollowsTheRepositoryIncludingAnEmptyMiss();
    void nestedNotifyAllRepaintsAndStartsNoRefresh();

    // Brief 10 PR 5 seam 7: artwork and caption take their keys from the
    // repository. The fixture is the miss path only.
    void liveVisibleDayKeysArtworkAndCaption();
    void emptyLiveTitleIdlesArtworkAndStillKeysTheCaptionByDate();
    void heroMemoryKeysThePortNameFromTheRepository();
    void liveHeroMissStaysEmptyAndNeverPicksAPlate();
    void prefetchWalksTheRepositoryCalendarNotTheFixture();
    void prefetchRewalksWhenTheLiveCalendarLands();
    void fixtureSourceStillKeysTheFixturePortTitleAndDate();
    void verifyUiSaysKeysNoLongerComeFromTheFixtureJson();

    // Brief 11 PR 3 seam 3: the diary paints whatever the repository resolved.
    // Today owns no diary channel, no ensureDay(), no timer and no request; it
    // repaints on changed() and it never asks which source answered.
    void fixtureDiaryPaintsFiveHalifaxRowsAndTheGardenCafeSheet();
    void anIdleDiaryWithALeftoverCacheFileStillPaintsTheFixtureFive();
    void aDateThatIsNotTheFixturePagePaintsNoRowsNotTheLastList();
    void lastGoodPaintsSixSeedRowsAndKeepsTheReturnRowRed();
    void anAnsweredEmptyDayPaintsNoRowsAndKeepsTheChipSilent();
    void aLiveDiaryThatGoesOfflineKeepsItsRowsAndPaintsTheChip();
    void aSameDayRefreshKeepsTheSelectedOccasionById();
    void aVisibleDayChangeResetsTheSelection();
    void aLiveReplaceOfFixtureRowsResetsTheSelection();
    void aKeptSelectionReEnsuresItsOwnOccasionArt();
    void theViewModelOwnsNoDiaryChannelTimerOrRequest();

    // Brief 11 PR 4: the repository owns the 60 s re-list and the prefetch walk.
    // Today gains no timer and no request; it repaints on changed().
    void aRepositoryRefreshChangesTheRowCountThroughTheChangedSignal();
    void theViewModelStartsNoDiaryRequestWhenTheRepositoryRefreshes();

    // Brief 12 PR 4 seam 5: K7. The repository has already chosen the source,
    // so this getter branches on that one answer and formats from the row.
    void liveAshoreRangeIsFormattedFromTheVisibleRow();
    void aStaleAshoreWindowNeverPaintsWithoutTheChip();
    void anInFlightCheckStillPaintsTheLastGoodWindow();
    void theFixtureArmKeepsItsAuthoredSentence();
    void aLiveSeaDayPaintsNoWindowAndNoFixtureLeak();
    void aLiveHalfWindowPaintsNothing();
    void aLiveDayWithNoRowPaintsNoWindow();
    void aSeaDayHideDoesNotClearAnotherDaysWindow();

    void todayReadsFakeRepository();
    void todayPagesThroughFakeRepository();
    void todayNotifiesWhenFakeEmitsChanged();
    void todayCreateWiresFixtureRepository();
    void notifyAllPlantsFixtureTripWindowOnScanSession();
    void todayStillPaintsTheFixtureInThisPr();
    void dayEventsAndEmptyCalendarGuards();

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

void TstTodayViewModel::init()
{
    m_repos.clear();
    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qunsetenv("TP_ARTWORK_EMAIL");
    TodayViewModel::setCreateAttach(nullptr);
    ArtworkPipelineLog::instance().setPath(QString());
    QVERIFY(m_fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
}

void TstTodayViewModel::todayReadsFixture()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, September 28"));
    QVERIFY(vm.occasions());
    QCOMPARE(vm.occasions()->rowCount(), 4);
}

void TstTodayViewModel::syncFaultFollowsTheRepository()
{
    TodayViewModel bare(nullptr);
    bare.setTripRepository(nullptr);
    QCOMPARE(bare.syncFault(), TodayViewModel::NoSyncFault);

    FakeTripRepository repo;
    repo.setState(SyncState::Failed);
    bare.setTripRepository(&repo);
    QCOMPARE(bare.syncFault(), TodayViewModel::FailedSyncFault);

    repo.setState(SyncState::Offline);
    QCOMPARE(bare.syncFault(), TodayViewModel::OfflineSyncFault);

    repo.setState(SyncState::Ready);
    repo.setOccasionState(QStringLiteral("ready"));
    QCOMPARE(bare.syncFault(), TodayViewModel::NoSyncFault);
}

void TstTodayViewModel::todayReadsEveryProperty()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    tpSweepProperties(&vm);
}

void TstTodayViewModel::selectDateMovesTheRepository()
{
    FakeTripRepository fake;
    TripData halifax;
    halifax.date = QDate(2026, 9, 28);
    TripData sydney;
    sydney.date = QDate(2026, 9, 29);
    fake.setDays({halifax, sydney});
    TodayViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QCOMPARE(vm.tripRepository(), &fake);
    vm.selectDate(QDate(2026, 9, 29));
    QCOMPARE(fake.snapshot().visible.date, QDate(2026, 9, 29));
}

void TstTodayViewModel::selectDateMissLeavesTheDay()
{
    FakeTripRepository fake;
    TripData halifax;
    halifax.date = QDate(2026, 9, 28);
    fake.setDays({halifax});
    TodayViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    vm.selectDate(QDate(2030, 1, 1));
    QCOMPARE(fake.snapshot().visible.date, QDate(2026, 9, 28));
}

void TstTodayViewModel::dateLabelComesFromTheFixture()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, September 28"));
}

void TstTodayViewModel::journalLineNamesTheShipAndTheDay()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.journalLine(), QStringLiteral("Escape · day 3 of 17"));
}

void TstTodayViewModel::stampReadsThePortAndTheVoyageDate()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.stampPlace(), QStringLiteral("HALIFAX"));
    QCOMPARE(vm.stampRegion(), QStringLiteral("CANADA"));
    QCOMPARE(vm.stampDate(), QStringLiteral("28 SEP 2026"));
}

void TstTodayViewModel::stampDropsTheRegionWhenThePortHasNone()
{
    FixtureTrip oneWord(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-one-word-port.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"portTitle":"Positano"})");
    f.close();
    QVERIFY(oneWord.load(path));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&oneWord));
    QCOMPARE(vm.stampPlace(), QStringLiteral("POSITANO"));
    QVERIFY(vm.stampRegion().isEmpty());
    QFile::remove(path);
}

void TstTodayViewModel::postcardCaptionIsTheNote()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.postcardCaption(),
             QStringLiteral("the morning we went ashore"));
}

void TstTodayViewModel::postcardCaptionPrefersBundleText()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-cap-bundle.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"entries":{"2026-09-28":{"text":"We sat on the rail.","sha256":"x","subject_key":"days:2026-09-28"}}})");
    f.close();
    QVERIFY(fixture.loadCaptionsManifest(path));
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    QCOMPARE(vm.postcardCaption(), QStringLiteral("We sat on the rail."));
    QFile::remove(path);
}

void TstTodayViewModel::ashoreRangeComesFromTheFixture()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.ashoreRange(), QStringLiteral("ashore 8:00 – 4:30"));
}

void TstTodayViewModel::selectionDrivesTheDetailText()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    vm.setSelectedOccasion(0);
    QCOMPARE(vm.selectedOccasion(), 0);
    QCOMPARE(vm.detailTime(), QStringLiteral("7:30 AM"));
    QCOMPARE(vm.detailName(), QStringLiteral("Breakfast"));
    QVERIFY(vm.detailBody().contains(QStringLiteral("Garden Cafe")));
}

void TstTodayViewModel::selectionFallsBackToTheNoteLine()
{
    FixtureTrip bare(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-no-detail.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"occasions":[{"time":"1:00","name":"Walk","note":"Flat shoes"}]})");
    f.close();
    QVERIFY(bare.load(path));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&bare));
    vm.setSelectedOccasion(0);
    QCOMPARE(vm.detailBody(), QStringLiteral("Flat shoes"));
    QFile::remove(path);
}

void TstTodayViewModel::selectionOutOfRangeReadsEmpty()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    vm.setSelectedOccasion(99);
    QVERIFY(vm.detailTime().isEmpty());
    QVERIFY(vm.detailName().isEmpty());
    QVERIFY(vm.detailBody().isEmpty());

    vm.setSelectedOccasion(-1);
    QVERIFY(vm.detailTime().isEmpty());
    QVERIFY(vm.detailHeroSource().isEmpty());
}

void TstTodayViewModel::detailHeroSourceUsesPlateWhenNoCache()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    vm.setSelectedOccasion(0);
    QVERIFY(vm.detailHeroSource().contains(QStringLiteral("plate_port.webp")));
    QVERIFY(!vm.detailHeroSource().contains(QStringLiteral("http://")));
}

void TstTodayViewModel::detailHeroSourcePrefersOccasionCache()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
    const QByteArray bytes = QByteArrayLiteral("RIFF....WEBP-breakfast");
    const QString sha = QStringLiteral(
        "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc");
    const QString key = ArtworkEnsure::occasionSubjectKey(
        ArtworkEnsure::getUniqueID(QStringLiteral("occ1")));
    QVERIFY(!cache.write(key, QStringLiteral("postcard"), bytes, sha,
                         QStringLiteral("art-b"), 1080, 720).isEmpty());

    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-occ-art.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","date":"2026-09-28","occasions":[{"time":"8:00 AM","name":"Breakfast","start":"08:00","dayId":"day4","id":"occ1"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setCacheRoot(tmp.path());

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    vm.setArtworkChannel(&channel);
    vm.setSelectedOccasion(0);
    QCOMPARE(vm.detailHeroSource(), channel.cachedFileUrlFor(key));
    QVERIFY(vm.detailHeroSource().startsWith(QStringLiteral("file:")));
    QFile::remove(path);
}

void TstTodayViewModel::detailHeroSourceEmptyWhenNothingSelected()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QVERIFY(vm.detailHeroSource().isEmpty());
}

void TstTodayViewModel::detailHeroSourceEmptyOnLiveChannelWhenCacheEmpty()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-occ-live.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","date":"2026-09-28","occasions":[{"time":"8:00 AM","name":"Breakfast","start":"08:00","dayId":"day4","id":"occ1"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    vm.setBaseUrl(QStringLiteral("http://127.0.0.1:18091"));
    vm.setSelectedOccasion(0);
    QVERIFY(vm.detailHeroSource().isEmpty());
    QVERIFY(!vm.detailHeroSource().contains(QStringLiteral("plate_port")));
    QFile::remove(path);
}

void TstTodayViewModel::detailHeroSourceUsesBundledArtworkKey()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-occ-key.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","occasions":[{"time":"8:00 AM","name":"Breakfast","artworkKey":"day4-halifax"}]})");
    f.close();
    QVERIFY(fixture.load(path));
    QVERIFY(fixture.loadManifest(
        QStringLiteral(":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json")));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    vm.setSelectedOccasion(0);
    QVERIFY(vm.detailHeroSource().contains(QStringLiteral("day4-halifax")));
    QVERIFY(vm.detailHeroSource().startsWith(QStringLiteral("qrc:")));
    QFile::remove(path);
}

void TstTodayViewModel::selectingOccasionWithIdCallsEnsure()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-occ-id.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","date":"2026-09-28","occasions":[{"time":"8:00 AM","name":"Breakfast","start":"08:00","dayId":"day4","id":"occ1"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(QStringLiteral("http://artwork-channel.test"));
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(QStringLiteral("http://artwork-channel.test"));
    vm.setSelectedOccasion(0);
    QTRY_VERIFY(fake.calls().size() >= 1);
    QFile::remove(path);
}

void TstTodayViewModel::selectingOccasionWithoutIdDoesNotNetwork()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-occ-noid.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","occasions":[{"time":"8:00 AM","name":"Breakfast","start":"08:00","dayId":"day4"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    vm.setArtworkChannel(&channel);
    vm.setSelectedOccasion(0);
    QCOMPARE(fake.calls().size(), 0);
    QFile::remove(path);
}

void TstTodayViewModel::selectingOccasionWithoutIdLooksUpWhenLive()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-occ-lookup.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","date":"2026-09-28","occasions":[{"time":"8:00 AM","name":"Breakfast","dayId":"day4"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    FakeArtworkTransport fake;
    ArtworkReply auth;
    auth.status = 200;
    auth.body = QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}");
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"), auth);
    ArtworkReply occ;
    occ.status = 200;
    occ.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"occ-b\",\"start\":\"08:00\","
        "\"label\":\"Breakfast\",\"scope\":\"scope-1\"}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/occasions/records"), occ);
    ArtworkReply arts;
    arts.status = 200;
    arts.body = QByteArrayLiteral("{\"items\":[]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"), arts);
    ArtworkReply created;
    created.status = 201;
    created.body = QByteArrayLiteral("{\"id\":\"art-new\",\"status\":\"requested\"}");
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/artworks/records"), created);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(QStringLiteral("http://artwork-channel.test"));
    vm.setSelectedOccasion(0);
    QTRY_VERIFY(fake.count(QStringLiteral("GET"),
                           QStringLiteral("/api/collections/occasions/records")) >= 1);
    QFile::remove(path);
}

void TstTodayViewModel::selectingOccasionWithoutUrlStillEnsures()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-occ-nourl.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","date":"2026-09-28","occasions":[{"time":"8:00 AM","name":"Breakfast","start":"08:00","dayId":"day4","id":"occ1"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setCacheRoot(tmp.path());

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    vm.setArtworkChannel(&channel);
    vm.setSelectedOccasion(0);
    ArtworkCache cache(tmp.path());
    QTRY_COMPARE(cache.pendingRequests().size(), 1);
    QFile::remove(path);
}

void TstTodayViewModel::detailHeroSourceWithoutDayIdUsesPlate()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-occ-noday.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","occasions":[{"time":"8:00 AM","name":"Breakfast","id":"occ1"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    vm.setArtworkChannel(&channel);
    vm.setSelectedOccasion(0);
    QVERIFY(vm.detailHeroSource().contains(QStringLiteral("plate_port.webp")));
    QFile::remove(path);
}

void TstTodayViewModel::detailHeroSourceParsesTimeWhenStartMissing()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
    // C40: the plate is keyed on the day's DATE, so the fixture day below
    // carries one and the cache is primed under it.
    const QString key = ArtworkEnsure::occasionSubjectKey(
        QDate(2026, 9, 28), QStringLiteral("08:00"), QStringLiteral("Breakfast"));
    QVERIFY(!cache.write(key, QStringLiteral("postcard"),
                         QByteArrayLiteral("RIFF....WEBP"), QStringLiteral("abc"),
                         QStringLiteral("art-b"), 1080, 720).isEmpty());

    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-occ-time.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","date":"2026-09-28","occasions":[{"time":"8:00 AM","name":"Breakfast","dayId":"day4"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setCacheRoot(tmp.path());
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    vm.setArtworkChannel(&channel);
    vm.setSelectedOccasion(0);
    QVERIFY(vm.detailHeroSource().startsWith(QStringLiteral("file:")));
    QFile::remove(path);
}

void TstTodayViewModel::detailHeroSourceUsesChannelDayId()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    ArtworkCache cache(tmp.path());
    FakeArtworkTransport fake;
    ArtworkReply auth;
    auth.status = 200;
    auth.body = QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}");
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"), auth);
    ArtworkReply days;
    days.status = 200;
    days.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\","
        "\"country\":\"Canada\",\"place_name\":\"Halifax\"}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/days/records"), days);
    ArtworkReply arts;
    arts.status = 200;
    arts.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"), arts);
    ArtworkReply file;
    file.status = 200;
    file.body = QByteArrayLiteral("webp-bytes");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"), file);
    ArtworkReply occ;
    occ.status = 200;
    occ.body = QByteArrayLiteral("{\"items\":[]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/occasions/records"), occ);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(QStringLiteral("http://artwork-channel.test"));
    vm.setTripRepository(wrap(&m_fixture));
    QTRY_VERIFY(!channel.dayId().isEmpty());

    // The fixture's live day is 2026-09-28; the key names that date, not the
    // day id the channel resolved (C40).
    const QString key = ArtworkEnsure::occasionSubjectKey(
        QDate(2026, 9, 28), QStringLiteral("07:30"), QStringLiteral("Breakfast"));
    QVERIFY(!cache.write(key, QStringLiteral("postcard"),
                         QByteArrayLiteral("RIFF....WEBP"), QStringLiteral("abc"),
                         QStringLiteral("art-b"), 1080, 720).isEmpty());
    vm.setSelectedOccasion(0);
    QVERIFY(vm.detailHeroSource().startsWith(QStringLiteral("file:")));
}

void TstTodayViewModel::detailHeroSourceUsesPrefetchedLabel()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    ArtworkReply auth;
    auth.status = 200;
    auth.body = QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}");
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"), auth);
    ArtworkReply days;
    days.status = 200;
    days.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\","
        "\"country\":\"Canada\",\"place_name\":\"Halifax\"}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/days/records"), days);
    ArtworkReply occ;
    occ.status = 200;
    occ.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"occ1\",\"start\":\"07:30\","
        "\"label\":\"Breakfast\",\"scope\":\"scope-1\"}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/occasions/records"), occ);
    ArtworkReply file;
    file.status = 200;
    file.body = QByteArrayLiteral("webp-bytes");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"), file);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.setPortTitle(QStringLiteral("Halifax, Canada"));
    channel.setBaseUrl(QStringLiteral("http://artwork-channel.test"));
    // C40: the occasion walk keys on the visible day's date, so it needs one.
    channel.setVisibleDate(QDate(2026, 9, 28));
    ArtworkReply dayArt;
    dayArt.status = 200;
    dayArt.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"), dayArt);
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    ArtworkReply occArt;
    occArt.status = 200;
    occArt.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:occ1\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"), occArt);
    channel.prefetchDayOccasions();
    QTRY_VERIFY(channel.cachedFileUrlForDayOccasion(0).startsWith(QStringLiteral("file:")));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setTripRepository(wrap(&m_fixture));
    vm.setSelectedOccasion(0);
    QTRY_VERIFY(vm.detailHeroSource().startsWith(QStringLiteral("file:")));
}

void TstTodayViewModel::detailHeroSourceIgnoresOtherLabelAtSameIndex()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    ArtworkReply auth;
    auth.status = 200;
    auth.body = QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}");
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"), auth);
    ArtworkReply days;
    days.status = 200;
    days.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\","
        "\"country\":\"Canada\",\"place_name\":\"Halifax\"}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/days/records"), days);
    ArtworkReply occ;
    occ.status = 200;
    occ.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"occ-ashore\",\"start\":\"07:30\","
        "\"label\":\"Ashore / tender\",\"scope\":\"scope-1\"}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/occasions/records"), occ);
    ArtworkReply file;
    file.status = 200;
    file.body = QByteArrayLiteral("webp-bytes");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"), file);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.setPortTitle(QStringLiteral("Halifax, Canada"));
    channel.setBaseUrl(QStringLiteral("http://artwork-channel.test"));
    // C40: the occasion walk keys on the visible day's date, so it needs one.
    channel.setVisibleDate(QDate(2026, 9, 28));
    ArtworkReply dayArt;
    dayArt.status = 200;
    dayArt.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"), dayArt);
    channel.ensurePostcard();
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    ArtworkReply occArt;
    occArt.status = 200;
    occArt.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:occ-ashore\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"), occArt);
    channel.prefetchDayOccasions();
    QTRY_VERIFY(channel.cachedFileUrlForDayOccasion(0).startsWith(QStringLiteral("file:")));
    QVERIFY(channel.cachedFileUrlForOccasion( QDate(2026, 9, 28), QStringLiteral("07:30"),
                                             QStringLiteral("Breakfast"))
                .isEmpty());

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setTripRepository(wrap(&m_fixture));
    vm.setSelectedOccasion(0);
    QVERIFY(!vm.detailHeroSource().startsWith(QStringLiteral("file:")));
}

void TstTodayViewModel::pollTimerRunsWhenOccasionPollingAndHeroReady()
{
    FakeArtworkTransport fake;
    ArtworkReply auth;
    auth.status = 200;
    auth.body = QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}");
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"), auth);
    ArtworkReply days;
    days.status = 200;
    days.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\","
        "\"country\":\"Canada\",\"place_name\":\"Halifax\"}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/days/records"), days);
    ArtworkReply file;
    file.status = 200;
    file.body = QByteArrayLiteral("webp-bytes");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"), file);
    ArtworkReply occ;
    occ.status = 200;
    occ.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"occ-b\",\"start\":\"07:30\","
        "\"label\":\"Breakfast\",\"scope\":\"scope-1\"}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/occasions/records"), occ);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    channel.setPollIntervalMs(60000);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    channel.setCacheRoot(tmp.path());
    ArtworkReply dayArt;
    dayArt.status = 200;
    dayArt.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"), dayArt);
    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(QStringLiteral("http://artwork-channel.test"));
    vm.setTripRepository(wrap(&m_fixture));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));

    ArtworkReply inflight;
    inflight.status = 200;
    inflight.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-new\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:2026-09-28/07-30/breakfast\"}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"), inflight);
    vm.setSelectedOccasion(0);
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    QTRY_VERIFY(channel.isPolling());
}

void TstTodayViewModel::repeatedSelectionDoesNotEmit()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    vm.setSelectedOccasion(2);

    QSignalSpy spy(&vm, &TodayViewModel::selectedOccasionChanged);
    vm.setSelectedOccasion(2);
    QCOMPARE(spy.count(), 0);
    vm.setSelectedOccasion(3);
    QCOMPARE(spy.count(), 1);
}

void TstTodayViewModel::selectionClampsWhenListShrinks()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    vm.setSelectedOccasion(4);
    QCOMPARE(vm.selectedOccasion(), 4);

    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-shrink.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"occasions":[{"time":"1:00","name":"A"},{"time":"2:00","name":"B"}]})");
    f.close();
    QVERIFY(m_fixture.load(path));
    QCOMPARE(vm.selectedOccasion(), -1);
    QVERIFY(vm.detailName().isEmpty());
    QFile::remove(path);
}

void TstTodayViewModel::selectionResetsWhenListEmpties()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    vm.setSelectedOccasion(2);

    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-empty-occ.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"occasions":[]})");
    f.close();
    QVERIFY(m_fixture.load(path));
    QCOMPARE(vm.selectedOccasion(), -1);
    QVERIFY(vm.detailName().isEmpty());
    QFile::remove(path);
}

void TstTodayViewModel::pagingResetsSelectedOccasionWhenNewDayStillHasTheIndex()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    vm.setSelectedOccasion(2);
    QCOMPARE(vm.selectedOccasion(), 2);
    QCOMPARE(vm.occasions()->rowCount(), 4);

    vm.selectNextDay();
    QVERIFY(vm.occasions()->rowCount() > 2);
    QCOMPARE(vm.selectedOccasion(), -1);
}

void TstTodayViewModel::todayWithoutFixtureIsEmpty()
{
    TodayViewModel vm(nullptr);
    QVERIFY(vm.heroSource().isEmpty());
    QVERIFY(vm.dateLabel().isEmpty());
    QVERIFY(vm.detailName().isEmpty());
    QVERIFY(vm.journalLine().isEmpty());
    QVERIFY(vm.stampPlace().isEmpty());
    QVERIFY(vm.stampRegion().isEmpty());
    QVERIFY(vm.stampDate().isEmpty());
    QVERIFY(vm.postcardCaption().isEmpty());
    QVERIFY(vm.ashoreRange().isEmpty());
    QVERIFY(vm.fixtureBanner().isEmpty());
    QVERIFY(vm.occasions());
    QCOMPARE(vm.occasions()->rowCount(), 0);
}

void TstTodayViewModel::occasionModelCarriesNamedRoles()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    QAbstractItemModel *model = vm.occasions();
    const QHash<int, QByteArray> roles = model->roleNames();
    const QList<QByteArray> expected{"time", "name", "note", "detail",
                                     "clock", "meridiem", "eyebrow", "critical",
                                     "timeColor", "nameColor", "meridiemColor"};
    for (const QByteArray &role : expected)
        QVERIFY2(roles.key(role, -1) >= 0, role.constData());
    QCOMPARE(roles.key("icon", -1), -1);
    QCOMPARE(roles.key("image", -1), -1);

    const QModelIndex first = model->index(0, 0);
    QCOMPARE(model->data(first, roles.key("time")).toString(), QStringLiteral("7:30 AM"));
    QCOMPARE(model->data(first, roles.key("name")).toString(), QStringLiteral("Breakfast"));
    QCOMPARE(model->data(first, roles.key("note")).toString(),
             QStringLiteral("Garden Cafe, deck 15"));
    QVERIFY(model->data(first, roles.key("detail")).toString().contains(QStringLiteral("Garden")));
}

void TstTodayViewModel::occasionModelCarriesTheDiaryRoles()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    QAbstractItemModel *model = vm.occasions();
    const QHash<int, QByteArray> roles = model->roleNames();
    const SkinTokens &tokens = SkinController::instance()->tokens();

    const QModelIndex first = model->index(0, 0);
    QCOMPARE(model->data(first, roles.key("clock")).toString(), QStringLiteral("7:30"));
    QCOMPARE(model->data(first, roles.key("meridiem")).toString(), QStringLiteral("am"));
    QVERIFY(model->data(first, roles.key("eyebrow")).toString().isEmpty());
    QCOMPARE(model->data(first, roles.key("critical")).toBool(), false);
    QCOMPARE(model->data(first, roles.key("timeColor")).value<QColor>(), tokens.navy);
    QCOMPARE(model->data(first, roles.key("nameColor")).value<QColor>(), tokens.ink);
    QCOMPARE(model->data(first, roles.key("meridiemColor")).value<QColor>(), tokens.muted);

    const QModelIndex ringed = model->index(2, 0);
    QCOMPARE(model->data(ringed, roles.key("clock")).toString(), QStringLiteral("3:40"));
    QCOMPARE(model->data(ringed, roles.key("meridiem")).toString(), QStringLiteral("pm"));
    QCOMPARE(model->data(ringed, roles.key("eyebrow")).toString(),
             QStringLiteral("DON'T MISS THE BOAT"));
    QCOMPARE(model->data(ringed, roles.key("critical")).toBool(), true);
    QCOMPARE(model->data(ringed, roles.key("timeColor")).value<QColor>(), tokens.penRed);
    QCOMPARE(model->data(ringed, roles.key("nameColor")).value<QColor>(), tokens.penRed);
}

void TstTodayViewModel::occasionModelRejectsBadIndexAndRole()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QAbstractItemModel *model = vm.occasions();

    QVERIFY(!model->data(QModelIndex(), Qt::DisplayRole).isValid());
    QVERIFY(!model->data(model->index(99, 0), model->roleNames().key("time")).isValid());
    QVERIFY(!model->data(model->index(0, 0), Qt::DisplayRole).isValid());

    QStandardItemModel other;
    other.appendRow(new QStandardItem(QStringLiteral("x")));
    QVERIFY(!model->data(other.index(0, 0), model->roleNames().key("time")).isValid());
}

void TstTodayViewModel::occasionModelRejectsStaleIndexAfterReset()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QAbstractItemModel *model = vm.occasions();
    const QModelIndex stale = model->index(0, 0);
    QVERIFY(stale.isValid());
    QVERIFY(model->data(stale, model->roleNames().key("time")).isValid());

    vm.setTripRepository(wrap(nullptr));
    QCOMPARE(model->rowCount(), 0);
    QVERIFY(stale.isValid());
    QVERIFY(!model->data(stale, model->roleNames().key("time")).isValid());
}

void TstTodayViewModel::occasionModelCountsNoChildRows()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QAbstractItemModel *model = vm.occasions();
    QCOMPARE(model->rowCount(model->index(0, 0)), 0);
}

void TstTodayViewModel::todayNotifiesWhenAttachedFixtureChanges()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    QSignalSpy journal(&vm, &TodayViewModel::journalChanged);
    QSignalSpy fixture(&vm, &TodayViewModel::fixtureChanged);
    QSignalSpy dateLabel(&vm, &TodayViewModel::dateLabelChanged);
    QSignalSpy occasions(&vm, &TodayViewModel::occasionsChanged);
    QSignalSpy detail(&vm, &TodayViewModel::detailChanged);

    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-today-trip-changed.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"shipShortName":"Prima","dayNumber":2,"dayCount":10})");
    f.close();
    QVERIFY(m_fixture.load(path));

    QCOMPARE(journal.count(), 1);
    QCOMPARE(fixture.count(), 1);
    QCOMPARE(dateLabel.count(), 1);
    QCOMPARE(occasions.count(), 1);
    QCOMPARE(detail.count(), 1);
    QCOMPARE(vm.journalLine(), QStringLiteral("Prima · day 2 of 10"));
    QFile::remove(path);
}

void TstTodayViewModel::setFixtureDisconnectsTheOldFixture()
{
    FixtureTrip other(nullptr);
    QVERIFY(other.load(QStringLiteral(TP_FIXTURE_JSON)));

    TodayViewModel today(nullptr);
    today.setTripRepository(wrap(&m_fixture));
    today.setTripRepository(wrap(&other));

    QSignalSpy todayJournal(&today, &TodayViewModel::journalChanged);

    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-old-fixture.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"shipShortName":"Prima"})");
    f.close();

    QVERIFY(m_fixture.load(path));
    QCOMPARE(todayJournal.count(), 0);

    QVERIFY(other.load(path));
    QCOMPARE(todayJournal.count(), 1);
    QFile::remove(path);
}

void TstTodayViewModel::fixtureBannerReadsTheLabel()
{
    TodayViewModel today(nullptr);
    today.setTripRepository(wrap(&m_fixture));
    QCOMPARE(today.fixtureBanner(), QStringLiteral("design fixture - not sync"));
}

void TstTodayViewModel::todayCloseLabelIsComposed()
{
    TodayViewModel vm(nullptr);
    QCOMPARE(vm.closeLabel(), QStringLiteral("Close"));
}

namespace {

void wireCaptureForTake(CaptureController *cap, const QString &tmp,
                        FakeCaptureIndex *index, FakeMediaSource *media,
                        FakeClockSource *clock, FakeLocationSource *location,
                        FakeStorageSource *storage, FakePlatformServices *platform)
{
    cap->setIndex(index);
    cap->setPlatform(platform);
    cap->setMediaRoot(QDir(tmp).filePath(QStringLiteral("captures")));
    cap->setAppStatePath(QDir(tmp).filePath(QStringLiteral("app_state.json")));
    cap->setSources(media, clock, location, storage);
}

void unwireCapture(CaptureController *cap)
{
    cap->setIndex(nullptr);
    cap->setSources(nullptr, nullptr, nullptr, nullptr);
    cap->setPlatform(nullptr);
    cap->setPicker(nullptr);
    cap->setScanner(nullptr);
    cap->setScanState(nullptr);
    cap->setAppStatePath(QString());
    cap->setMediaRoot(QString());
}

} // namespace

void TstTodayViewModel::todayPushesCaptureDayStampFromVisibleDay()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeCaptureIndex index;
    FakeMediaSource media;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    FakePlatformServices platform;
    CaptureController *cap = CaptureController::instance();
    wireCaptureForTake(cap, tmp.path(), &index, &media, &clock, &location,
                       &storage, &platform);
    cap->startVoice();
    cap->stopVoice();
    QCOMPARE(index.listVisible().size(), 1);
    QCOMPARE(index.listVisible().at(0).offsetSource, QStringLiteral("day_field"));
    QCOMPARE(index.listVisible().at(0).shipOffsetMin, std::optional<int>{-180});
    QCOMPARE(index.listVisible().at(0).dayDate, QStringLiteral("2026-09-28"));
    unwireCapture(cap);
}

void TstTodayViewModel::todayPushesEmptyDayStampWithoutADay()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(nullptr);

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeCaptureIndex index;
    FakeMediaSource media;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    FakePlatformServices platform;
    CaptureController *cap = CaptureController::instance();
    wireCaptureForTake(cap, tmp.path(), &index, &media, &clock, &location,
                       &storage, &platform);
    cap->startVoice();
    cap->stopVoice();
    QCOMPARE(index.listVisible().size(), 1);
    QVERIFY(index.listVisible().at(0).dayDate.isEmpty());
    QCOMPARE(index.listVisible().at(0).offsetSource, QStringLiteral("unknown"));
    unwireCapture(cap);
}

void TstTodayViewModel::takeDoesNotCallArtworkTransport()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    vm.setArtworkChannel(&channel);

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeCaptureIndex index;
    FakeMediaSource media;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    FakePlatformServices platform;
    CaptureController *cap = CaptureController::instance();
    wireCaptureForTake(cap, tmp.path(), &index, &media, &clock, &location,
                       &storage, &platform);
    const int before = fake.calls().size();
    cap->startVoice();
    cap->stopVoice();
    QCOMPARE(fake.calls().size(), before);
    QCOMPARE(index.listVisible().size(), 1);

    FakePhotoPicker picker;
    PickedPhoto photo;
    photo.bytes = QByteArrayLiteral("\xFF\xD8\xFF\xD9");
    photo.filename = QStringLiteral("a.jpg");
    picker.photos = {photo};
    cap->setPicker(&picker);
    cap->importPhotos();
    QCOMPARE(fake.calls().size(), before);
    QCOMPARE(index.listVisible().size(), 2);

    FakeLibraryScanner scanner;
    LibraryItem item;
    item.key = QStringLiteral("scan");
    item.filename = QStringLiteral("scan.jpg");
    item.mime = QStringLiteral("image/jpeg");
    item.kind = QStringLiteral("photo");
    item.bytes = QByteArray::fromHex("ffd8ffe000104a46494600010100000100010000ffd9");
    item.thumbnail = item.bytes;
    item.mtime = QDateTime(QDate(2026, 9, 28), QTime(15, 0, 0), QTimeZone::UTC);
    item.dateTakenMs = item.mtime.toMSecsSinceEpoch();
    item.generationAdded = 3;
    scanner.all.append(item);
    ScanState scanState(QDir(tmp.path()).filePath(QStringLiteral("captures")));
    TripWindow window;
    window.start = QDate(2026, 9, 26);
    window.end = QDate(2026, 10, 12);
    for (QDate d = window.start.addDays(-1); d <= window.end.addDays(2); d = d.addDays(1)) {
        BinderDay day;
        day.date = d;
        day.id = d.toString(Qt::ISODate);
        day.shipOffsetMin = 0;
        window.days.append(day);
    }
    cap->setScanner(&scanner);
    cap->setScanState(&scanState);
    cap->setTripWindow(window);
    cap->scanOnOpen();
    QCOMPARE(fake.calls().size(), before);

    LibraryScan scan;
    scan.setScanner(&scanner);
    scan.setState(&scanState);
    scan.setIndex(&index);
    scan.setMediaRoot(QDir(tmp.path()).filePath(QStringLiteral("captures")));
    scan.setPlatform(&platform);
    scan.setStorage(&storage);
    scan.setClock(&clock);
    scan.setTrip(window);
    scan.open();
    QVERIFY(!scan.offers().isEmpty());
    QCOMPARE(scan.approve(scan.offers().at(0).key).added, 1);
    QCOMPARE(fake.calls().size(), before);
    unwireCapture(cap);
}

void TstTodayViewModel::takeAfterUnwireUsesStubDeviceId()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeCaptureIndex index;
    FakeMediaSource media;
    FakeClockSource clock;
    FakeLocationSource location;
    FakeStorageSource storage;
    FakePlatformServices platform(
        QStringLiteral("aaaaaaaa-bbbb-4ccc-8ddd-eeeeeeeeeeee"));
    CaptureController *cap = CaptureController::instance();
    wireCaptureForTake(cap, tmp.path(), &index, &media, &clock, &location,
                       &storage, &platform);
    cap->startVoice();
    cap->stopVoice();
    QCOMPARE(index.listVisible().last().deviceLocalId, platform.deviceId());
    unwireCapture(cap);

    FakeCaptureIndex after;
    cap->setIndex(&after);
    cap->setMediaRoot(QDir(tmp.path()).filePath(QStringLiteral("captures")));
    cap->setAppStatePath(QDir(tmp.path()).filePath(QStringLiteral("app_state.json")));
    cap->setSources(&media, &clock, &location, &storage);
    cap->startVoice();
    cap->stopVoice();
    QCOMPARE(after.listVisible().size(), 1);
    QCOMPARE(after.listVisible().at(0).deviceLocalId,
             stubPlatformServices()->deviceId());
    unwireCapture(cap);
}

void TstTodayViewModel::singletonFactoryWiresTheFixture()
{
    QQmlEngine engine;
    TodayViewModel *today = TodayViewModel::create(&engine, nullptr);
    QVERIFY(today);
    QCOMPARE(today->dateLabel(), QStringLiteral("Monday, September 28"));
    delete today;
}

void TstTodayViewModel::pagingThroughFixtureUpdatesThePage()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, September 28"));
    QCOMPARE(vm.journalLine(), QStringLiteral("Escape · day 3 of 17"));
    QCOMPARE(vm.occasions()->rowCount(), 4);
    QVERIFY(vm.isLiveDay());
    QVERIFY(vm.canGoPrev());
    QVERIFY(vm.canGoNext());

    vm.selectNextDay();
    QCOMPARE(vm.dateLabel(), QStringLiteral("Tuesday, September 29"));
    QCOMPARE(vm.journalLine(), QStringLiteral("Escape · day 4 of 17"));
    QCOMPARE(vm.stampPlace(), QStringLiteral("SYDNEY NS"));
    QCOMPARE(vm.stampRegion(), QStringLiteral("CANADA"));
    QVERIFY(vm.occasions()->rowCount() > 0);
    QVERIFY(vm.heroSource().contains(QStringLiteral("plate_port.webp")));
    QVERIFY(!vm.isLiveDay());

    vm.selectPrevDay();
    vm.selectPrevDay();
    QCOMPARE(vm.dateLabel(), QStringLiteral("Sunday, September 27"));
    QCOMPARE(vm.journalLine(), QStringLiteral("Escape · day 2 of 17"));
    QVERIFY(vm.heroSource().contains(QStringLiteral("plate_sea.webp")));
    QVERIFY(!vm.isLiveDay());

    vm.selectLiveDay();
    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, September 28"));
    QCOMPARE(vm.journalLine(), QStringLiteral("Escape · day 3 of 17"));
    QCOMPARE(vm.occasions()->rowCount(), 4);
    QVERIFY(vm.isLiveDay());
}

void TstTodayViewModel::pagerPropertiesFollowFixtureTrip()
{
    TodayViewModel vm(nullptr);
    QVERIFY(!vm.canGoPrev());
    QVERIFY(!vm.canGoNext());
    QVERIFY(!vm.isLiveDay());

    vm.setTripRepository(wrap(&m_fixture));
    QVERIFY(vm.canGoPrev());
    QVERIFY(vm.canGoNext());
    QVERIFY(vm.isLiveDay());

    QSignalSpy journal(&vm, &TodayViewModel::journalChanged);
    vm.selectNextDay();
    QCOMPARE(journal.count(), 1);
    QVERIFY(!vm.isLiveDay());
    QVERIFY(vm.canGoPrev());

    while (vm.canGoNext())
        vm.selectNextDay();
    QVERIFY(!vm.canGoNext());
    QVERIFY(vm.canGoPrev());
}

void TstTodayViewModel::hasAshoreRangeIsTrueOnHalifax()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.ashoreRange(), QStringLiteral("ashore 8:00 – 4:30"));
    QVERIFY(vm.hasAshoreRange());
}

void TstTodayViewModel::hasAshoreRangeIsFalseAfterSelectPrevDay()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QVERIFY(vm.hasAshoreRange());

    vm.selectPrevDay();
    QVERIFY(vm.ashoreRange().isEmpty());
    QVERIFY(!vm.hasAshoreRange());
}

// Brief 23 K4. Land day is the day kind the engine already uses (LeaveBy
// calls dayKind == "port" a port day), read off the same visible row every
// other getter reads.
void TstTodayViewModel::isLandDayIsTrueOnAPortDay()
{
    DayRow halifax;
    halifax.kind = QStringLiteral("port");
    halifax.portName = QStringLiteral("Halifax");
    halifax.date = QDate(2026, 9, 28);
    FakeTripRepository fake;
    fake.setVisibleRow(halifax);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QVERIFY(vm.isLandDay());
}

void TstTodayViewModel::isLandDayIsFalseOnASeaDay()
{
    DayRow crossing;
    crossing.kind = QStringLiteral("sea");
    crossing.portName = QStringLiteral("Atlantic Crossing");
    crossing.date = QDate(2026, 10, 5);
    FakeTripRepository fake;
    fake.setVisibleRow(crossing);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QVERIFY(!vm.isLandDay());
    QVERIFY(vm.portName() == QStringLiteral("Atlantic Crossing"));
}

void TstTodayViewModel::isLandDayIsFalseWithoutADay()
{
    FakeTripRepository empty;
    TodayViewModel vm(nullptr);
    vm.setTripRepository(&empty);
    QVERIFY(!vm.isLandDay());
    QVERIFY(vm.portName().isEmpty());
}

void TstTodayViewModel::portNameReadsTheVisiblePort()
{
    DayRow palma;
    palma.kind = QStringLiteral("port");
    palma.portName = QStringLiteral("Palma de Mallorca");
    palma.date = QDate(2026, 10, 8);
    FakeTripRepository fake;
    fake.setVisibleRow(palma);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QCOMPARE(vm.portName(), QStringLiteral("Palma de Mallorca"));
}

void TstTodayViewModel::landDayAndPortNameFollowTheDayFlip()
{
    FakeTripRepository fake;
    TodayViewModel vm(nullptr);
    vm.setTripRepository(&fake);

    DayRow halifax;
    halifax.kind = QStringLiteral("port");
    halifax.portName = QStringLiteral("Halifax");
    halifax.date = QDate(2026, 9, 28);
    fake.setVisibleRow(halifax);
    fake.emitChanged();

    QSignalSpy journalSpy(&vm, &TodayViewModel::journalChanged);
    DayRow crossing;
    crossing.kind = QStringLiteral("sea");
    crossing.portName = QStringLiteral("Atlantic Crossing");
    crossing.date = QDate(2026, 10, 5);
    fake.setVisibleRow(crossing);
    fake.emitChanged();

    QCOMPARE(journalSpy.count(), 1);
    QVERIFY(!vm.isLandDay());
    QCOMPARE(vm.portName(), QStringLiteral("Atlantic Crossing"));
}

void TstTodayViewModel::hasAshoreRangeIsFalseWithoutFixture()
{
    TodayViewModel vm(nullptr);
    QVERIFY(vm.ashoreRange().isEmpty());
    QVERIFY(!vm.hasAshoreRange());
}

// Brief 23 K4: the ashore chip binds Today.isLandDay and Today.portName.
void TstTodayViewModel::isLandDayIsTrueOnTheHalifaxFixtureDay()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QVERIFY(vm.isLandDay());
    QCOMPARE(vm.portName(), QStringLiteral("Halifax"));
}

void TstTodayViewModel::isLandDayIsFalseOnASeaDayAndPortNameIsEmpty()
{
    DayRow sea;
    sea.date = QDate(2026, 10, 5);
    sea.kind = QStringLiteral("sea");

    FakeTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisibleRow(sea);
    repo.setState(SyncState::Ready);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    QVERIFY(!vm.isLandDay());
    QVERIFY(vm.portName().isEmpty());
}

void TstTodayViewModel::isLandDayFollowsTheDayFlip()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QVERIFY(vm.isLandDay());

    vm.selectPrevDay();
    QVERIFY(!vm.isLandDay());
}

void TstTodayViewModel::stampReadsAtlanticCrossingOnOctoberFifth()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(vm.journalLine(), QStringLiteral("Escape · day 3 of 17"));
    while (vm.canGoNext() && vm.journalLine() != QStringLiteral("Escape · day 10 of 17"))
        vm.selectNextDay();

    QCOMPARE(vm.journalLine(), QStringLiteral("Escape · day 10 of 17"));
    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, October 5"));
    QCOMPARE(vm.stampPlace(), QStringLiteral("ATLANTIC CROSSING"));
    QVERIFY(vm.stampRegion().isEmpty());
}

static QString writeTempCacheFile()
{
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-seam6-cache.webp"));
    QFile f(path);
    if (!f.open(tpWrite | QIODevice::Truncate))
        return {};
    f.write("RIFF....WEBP");
    f.close();
    return path;
}

void TstTodayViewModel::heroSourcePrefersCacheFile()
{
    QVERIFY(m_fixture.loadManifest(
        QStringLiteral(":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json")));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QVERIFY(vm.heroSource().startsWith(QStringLiteral("qrc:")));

    const QString path = writeTempCacheFile();
    QVERIFY(!path.isEmpty());
    const QString fileUrl = QUrl::fromLocalFile(path).toString();
    vm.setCacheFileUrl(fileUrl);
    QCOMPARE(vm.heroSource(), fileUrl);
    QVERIFY(vm.heroSource().startsWith(QStringLiteral("file://")));
    QVERIFY(!vm.heroSource().contains(QStringLiteral("http://")));
    QFile::remove(path);
}

void TstTodayViewModel::heroSourceUsesBundleWhenCacheEmpty()
{
    QVERIFY(m_fixture.loadManifest(
        QStringLiteral(":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json")));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.heroSource(),
             QStringLiteral("qrc:/qt/qml/TripPlanner/assets/artwork/day4-halifax.830fb332.webp"));
}

void TstTodayViewModel::heroSourceUsesPlateWhenNoCacheAndNoBundle()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-seam6-plate.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"artworkKey":"missing-key","dayKind":"port"})");
    f.close();
    QVERIFY(fixture.load(path));
    const QString emptyMan = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-seam6-empty-man.json"));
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

void TstTodayViewModel::heroSourceEmptyWhenNothingKnown()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-seam6-nothing.json"));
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

void TstTodayViewModel::heroSourceStaysOnBundleWhileRequesting()
{
    QVERIFY(m_fixture.loadManifest(
        QStringLiteral(":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json")));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    vm.setArtworkState(QStringLiteral("requesting"));
    QCOMPARE(vm.heroSource(),
             QStringLiteral("qrc:/qt/qml/TripPlanner/assets/artwork/day4-halifax.830fb332.webp"));
    QVERIFY(!vm.heroSource().contains(QStringLiteral("http://")));
    QVERIFY(!vm.heroSource().contains(QStringLiteral("https://")));
    QVERIFY(!vm.heroSource().contains(QStringLiteral(":8091")));
}

void TstTodayViewModel::heroSourceFallsBackWhenChannelFailed()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-seam6-failed.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"artworkKey":"","dayKind":"port"})");
    f.close();
    QVERIFY(fixture.load(path));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    vm.setArtworkState(QStringLiteral("failed"));
    QCOMPARE(vm.heroSource(),
             QStringLiteral("qrc:/qt/qml/TripPlanner/assets/placeholders/plate_port.webp"));
    QVERIFY(!vm.heroSource().contains(QStringLiteral("http://")));
    QVERIFY(!vm.heroSource().contains(QStringLiteral(":8091")));
    QFile::remove(path);
}

namespace {

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");
const QString kArtworksPath = QStringLiteral("/api/collections/artworks/records");
const QString kTestHost = QStringLiteral("http://artwork-channel.test");

void scriptReply(FakeArtworkTransport &fake, const QString &method, const QString &path,
                 int status, const QByteArray &body)
{
    ArtworkReply reply;
    reply.status = status;
    reply.body = body;
    fake.script(method, path, reply);
}

void scriptAuthOk(FakeArtworkTransport &fake)
{
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}"));
}

void scriptHalifaxAndSydneyDays(FakeArtworkTransport &fake)
{
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral(
                    "{\"items\":["
                    "{\"id\":\"day-h\",\"scope\":\"scope-1\","
                    "\"country\":\"Canada\",\"place_name\":\"Halifax\"},"
                    "{\"id\":\"day-s\",\"scope\":\"scope-1\","
                    "\"country\":\"Canada\",\"place_name\":\"Sydney NS\"}"
                    "]}"));
    TpSegmentScript::scriptNone(fake);
}

void scriptEmptyArtworks(FakeArtworkTransport &fake)
{
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral("{\"items\":[]}"));
    scriptReply(fake, QStringLiteral("POST"), kArtworksPath, 201,
                QByteArrayLiteral(
                    "{\"id\":\"art-new\",\"status\":\"requested\","
                    "\"role\":\"postcard\"}"));
}

void scriptLivePostcard(FakeArtworkTransport &fake)
{
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\","
                    "\"image\":\"card.webp\",\"image_sha256\":\"abc\"}]}"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));
}

} // namespace

void TstTodayViewModel::portDayWithBaseUrlInvokesEnsurePostcard()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    QTRY_VERIFY(fake.count(QStringLiteral("POST"), kAuthPath) >= 1
                || fake.count(QStringLiteral("GET"), kDaysPath) >= 1);
}

void TstTodayViewModel::emptyUrlMakesZeroTransportCalls()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(fake.calls().size(), 0);
}

void TstTodayViewModel::heroSourcePrefersChannelCachedFileUrl()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\","
                    "\"country\":\"Canada\",\"place_name\":\"Halifax\"}]}"));
    TpSegmentScript::scriptNone(fake);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\","
                    "\"image\":\"card.webp\",\"image_sha256\":\"abc\","
                    "\"width\":1080,\"height\":720}]}"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    QVERIFY(channel.cachedFileUrl().startsWith(QStringLiteral("file:")));
    QCOMPARE(vm.heroSource(), channel.cachedFileUrl());
}

void TstTodayViewModel::todayHeroLogIncludesFilePathWhenReady()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString logPath = QDir(tmp.path()).filePath(QStringLiteral("artwork-pipeline.log"));
    ArtworkPipelineLog::instance().setPath(logPath);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\","
                    "\"country\":\"Canada\",\"place_name\":\"Halifax\"}]}"));
    TpSegmentScript::scriptNone(fake);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\","
                    "\"image\":\"card.webp\",\"image_sha256\":\"abc\","
                    "\"width\":1080,\"height\":720}]}"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    QTRY_COMPARE(vm.artworkState(), QStringLiteral("ready"));
    QVERIFY(vm.heroSource().startsWith(QStringLiteral("file:")));
    QVERIFY(vm.heroSource().contains(QStringLiteral("halifax")));

    QFile f(logPath);
    QVERIFY(f.open(QIODevice::ReadOnly));
    const QString text = QString::fromLatin1(f.readAll());
    QVERIFY(text.contains(QStringLiteral("today-hero ready")));
    QVERIFY(text.contains(QStringLiteral("file:")));
    QVERIFY(text.contains(QStringLiteral("halifax")));
}

void TstTodayViewModel::artworkStateForwardsChannelState()
{
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401,
                QByteArrayLiteral("{\"message\":\"invalid login\"}"));

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    QCOMPARE(vm.artworkState(), QStringLiteral("idle"));

    QSignalSpy spy(&vm, &TodayViewModel::artworkStateChanged);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("failed"));
    QCOMPARE(vm.artworkState(), QStringLiteral("failed"));
    QVERIFY(spy.count() >= 1);
}

void TstTodayViewModel::createWithoutAttachHasNoSession()
{
    QQmlEngine engine;
    TodayViewModel *today = TodayViewModel::create(&engine, nullptr);
    QVERIFY(today);
    QCOMPARE(today->findChild<ArtworkSession *>(), nullptr);
    QCOMPARE(today->artworkState(), QStringLiteral("idle"));
    delete today;
}

void TstTodayViewModel::envEmailOverrideStaysIdleWhenUrlAndPasswordUnset()
{
    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qputenv("TP_ARTWORK_EMAIL", "override@tripplanner.local");

    ArtworkSession session;
    session.configureFromEnvironment();
    QVERIFY(session.channel());
    QCOMPARE(session.channel()->password(), QString());
    session.channel()->ensurePostcard();
    QCOMPARE(session.channel()->artworkState(), QStringLiteral("idle"));
    QCOMPARE(session.channel()->token(), QString());

    qunsetenv("TP_ARTWORK_EMAIL");
}

void TstTodayViewModel::configureFromEnvironmentCopiesUrlAndPassword()
{
    qputenv("TP_URL", "http://artwork-channel.test");
    qputenv("TP_ARTWORK_PASSWORD", "env-secret");

    ArtworkSession session;
    session.configureFromEnvironment();
    QVERIFY(session.channel());
    QCOMPARE(session.channel()->password(), QStringLiteral("env-secret"));

    session.channel()->ensurePostcard();
    // Password is present. Idle here is missing country, not missing password.
    QCOMPARE(session.channel()->password(), QStringLiteral("env-secret"));
    QVERIFY(!session.channel()->password().isEmpty());

    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
}

void TstTodayViewModel::maybeEnsurePostcardReadsPasswordFromEnv()
{
    qputenv("TP_URL", "http://artwork-channel.test");
    qputenv("TP_ARTWORK_PASSWORD", "env-secret");
    qputenv("TP_ARTWORK_EMAIL", "override@tripplanner.local");

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptEmptyArtworks(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    QCOMPARE(channel.password(), QString());

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(channel.password(), QStringLiteral("env-secret"));
    QTRY_VERIFY(fake.count(QStringLiteral("POST"), kAuthPath) >= 1
                || fake.count(QStringLiteral("GET"), kDaysPath) >= 1);
    bool sawEmail = false;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method == QStringLiteral("POST") && call.url.path() == kAuthPath
            && call.json.contains("override@tripplanner.local")) {
            sawEmail = true;
            break;
        }
    }
    QVERIFY(sawEmail);

    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qunsetenv("TP_ARTWORK_EMAIL");
}

void TstTodayViewModel::pollTimerDrivesSecondListGet()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\","
                    "\"country\":\"Canada\",\"place_name\":\"Halifax\"}]}"));
    TpSegmentScript::scriptNone(fake);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"requested\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]}"));

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    channel.setPollIntervalMs(1);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
    const int afterAttach = fake.count(QStringLiteral("GET"), kArtworksPath);
    QTRY_VERIFY(afterAttach >= 1);

    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kArtworksPath) > afterAttach);
    QCOMPARE(vm.artworkState(), QStringLiteral("requesting"));
}

void TstTodayViewModel::emptyPasswordStaysIdleWithBaseUrl()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake, kArtworkDescriptor);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(vm.artworkState(), QStringLiteral("idle"));
    QCOMPARE(channel.artworkState(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstTodayViewModel::createHeroSourceNeverUsesRemoteUrl()
{
    QQmlEngine engine;
    TodayViewModel *today = TodayViewModel::create(&engine, nullptr);
    QVERIFY(today);
    QVERIFY(!today->heroSource().contains(QStringLiteral("http://")));
    QVERIFY(!today->heroSource().contains(QStringLiteral("https://")));
    QVERIFY(!today->heroSource().contains(QStringLiteral(":8091")));
    QVERIFY(!today->heroSource().contains(QStringLiteral("100.102.12.105")));
    delete today;
}

void TstTodayViewModel::selectNextDayReEnsuresNewPortTitle()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptEmptyArtworks(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    QTRY_COMPARE(channel.portName(), QStringLiteral("Halifax"));
    QCOMPARE(channel.country(), QStringLiteral("Canada"));
    QTRY_VERIFY(channel.subjectKey().contains(QStringLiteral("halifax")));
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= 1);
    const int daysAfterHalifax = fake.count(QStringLiteral("GET"), kDaysPath);

    vm.selectNextDay();
    QCOMPARE(vm.stampPlace(), QStringLiteral("SYDNEY NS"));
    QTRY_COMPARE(channel.portName(), QStringLiteral("Sydney NS"));
    QCOMPARE(channel.country(), QStringLiteral("Canada"));
    QTRY_VERIFY(channel.subjectKey().contains(QStringLiteral("sydney")));
    QVERIFY(!channel.subjectKey().contains(QStringLiteral("halifax")));
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) > daysAfterHalifax);
}

void TstTodayViewModel::selectPrevDayToSeaEnsuresDistinctKey()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptEmptyArtworks(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    QTRY_COMPARE(channel.portName(), QStringLiteral("Halifax"));
    QTRY_VERIFY(fake.count(QStringLiteral("POST"), kArtworksPath) >= 1);
    const int createPosts = fake.count(QStringLiteral("POST"), kArtworksPath);

    vm.selectPrevDay();
    QTRY_COMPARE(channel.portName(), QStringLiteral("Atlantic"));
    QVERIFY(channel.country().isEmpty());
    QTRY_COMPARE(channel.subjectKey(), QStringLiteral("days:/atlantic"));
    QVERIFY(channel.artworkState() != QStringLiteral("idle"));
    QTRY_VERIFY(fake.count(QStringLiteral("POST"), kArtworksPath) >= createPosts);
}

void TstTodayViewModel::attachEnsuresEveryPortDayAndLeavesHalifaxVisible()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptLivePostcard(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    int portDays = 0;
    for (const TripData &day : m_fixture.days()) {
        if (day.portTitle.contains(QLatin1Char(',')))
            ++portDays;
    }
    QVERIFY(portDays >= 11);
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= portDays);
    QCOMPARE(channel.portName(), QStringLiteral("Halifax"));
    QCOMPARE(channel.country(), QStringLiteral("Canada"));
    QTRY_VERIFY(channel.subjectKey().contains(QStringLiteral("halifax")));
}

void TstTodayViewModel::attachEnsuresUniqueLocationsIncludingSea()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptLivePostcard(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    int portDays = 0;
    int seaDays = 0;
    QSet<QString> unique;
    for (const TripData &day : m_fixture.days()) {
        if (!day.portTitle.isEmpty())
            unique.insert(day.portTitle);
        if (day.portTitle.contains(QLatin1Char(',')))
            ++portDays;
        else
            ++seaDays;
    }
    QVERIFY(seaDays >= 1);
    QVERIFY(unique.size() > portDays);
    QVERIFY(unique.contains(QStringLiteral("Atlantic")));
    QVERIFY(unique.contains(QStringLiteral("Atlantic crossing")));
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= unique.size());
}

void TstTodayViewModel::attachPrefetchRunsInlineAndQueuesNothing()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptLivePostcard(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    // Long poll interval: the poll timer must not add calls during the spin.
    channel.setPollIntervalMs(60000);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    QSet<QString> unique;
    for (const TripData &day : m_fixture.days()) {
        if (!day.portTitle.trimmed().isEmpty())
            unique.insert(day.portTitle);
    }
    QVERIFY(unique.size() >= 11);

    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= unique.size());
    const int daysAtAttach = fake.count(QStringLiteral("GET"), kDaysPath);

    // A queued walk would fire here and raise the count a second time.
    QCoreApplication::processEvents();
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), daysAtAttach);
    QCOMPARE(channel.portName(), QStringLiteral("Halifax"));
}

// Edge: two rows carry the same date. The walk keys on the date, so the second
// row must not start a second request under the first row's date.
void TstTodayViewModel::prefetchWalksADuplicateDateOnce()
{
    FixtureTrip dup(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-dup-date.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"label":"dup","shipShortName":"Escape","dayCount":3,"liveDate":"2026-09-28","days":[)"
            R"({"dayNumber":1,"date":"2026-09-28","dayKind":"port","portTitle":"Halifax, Canada","occasions":[]},)"
            R"({"dayNumber":2,"date":"2026-09-28","dayKind":"port","portTitle":"Sydney NS, Canada","occasions":[]},)"
            R"({"dayNumber":3,"date":"2026-09-29","dayKind":"port","portTitle":"Sydney NS, Canada","occasions":[]}]})");
    f.close();
    QVERIFY(dup.load(path));
    QCOMPARE(dup.days().size(), 3);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptLivePostcard(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&dup));

    auto collectDates = [&fake]() {
        QSet<QString> dates;
        for (const ArtworkCall &call : fake.calls()) {
            if (call.method != QStringLiteral("GET") || call.url.path() != kDaysPath)
                continue;
            const QString filter = QUrlQuery(call.url).queryItemValue(QStringLiteral("filter"));
            const QRegularExpression re(QStringLiteral("date ~ \"([0-9-]+)\""));
            const QRegularExpressionMatch match = re.match(filter);
            if (match.hasMatch())
                dates.insert(match.captured(1));
        }
        return dates;
    };
    QTRY_VERIFY(collectDates().contains(QStringLiteral("2026-09-28")));
    QTRY_VERIFY(collectDates().contains(QStringLiteral("2026-09-29")));
    QTRY_COMPARE(collectDates().size(), 2);
    bool sydneyOnTheHalifaxDate = false;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method != QStringLiteral("GET") || call.url.path() != kDaysPath)
            continue;
        const QString filter = QUrlQuery(call.url).queryItemValue(QStringLiteral("filter"));
        if (filter.contains(QStringLiteral("place_name = \"Sydney NS\""))
            && filter.contains(QStringLiteral("date ~ \"2026-09-28\""))) {
            sydneyOnTheHalifaxDate = true;
        }
    }
    QVERIFY(!sydneyOnTheHalifaxDate);
    QFile::remove(path);
}

// Edge: the key names no manifest row. The plate answers; a broken qrc path
// must never reach the Image source.
void TstTodayViewModel::detailHeroSourceFallsBackWhenTheArtworkKeyIsUnknown()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-occ-badkey.json"));
    QFile f(path);
    QVERIFY(f.open(tpWrite | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","occasions":[{"time":"8:00 AM","name":"Breakfast","artworkKey":"no-such-key"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&fixture));
    vm.setSelectedOccasion(0);
    QVERIFY(vm.detailHeroSource().contains(QStringLiteral("plate_port.webp")));
    QVERIFY(!vm.detailHeroSource().contains(QStringLiteral("no-such-key")));
    QFile::remove(path);
}

// Boundary: QML can hold an index the model no longer has. The stale index
// starts no occasion request and paints nothing.
void TstTodayViewModel::staleSelectionIndexMakesNoOccasionRequest()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    vm.setArtworkChannel(&channel);
    const int before = fake.calls().size();

    vm.setSelectedOccasion(m_fixture.data().occasions.size() + 5);
    QCOMPARE(fake.calls().size(), before);
    QVERIFY(vm.detailHeroSource().isEmpty());
    QVERIFY(vm.detailName().isEmpty());
}

// Error path: the cache file disappears under the app. The hero goes empty
// (K27 on a live channel) and the log still names the last path it knew.
void TstTodayViewModel::todayHeroLogKeepsTheLastPathWhenTheCacheFileVanishes()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    const QString logPath = QDir(tmp.path()).filePath(QStringLiteral("artwork-pipeline.log"));
    ArtworkPipelineLog::instance().setPath(logPath);

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\","
                    "\"image\":\"card.webp\",\"image_sha256\":\"abc\","
                    "\"width\":1080,\"height\":720}]}"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.setPollIntervalMs(60000);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    QTRY_VERIFY(vm.heroSource().startsWith(QStringLiteral("file:")));
    const QString ready = vm.heroSource();
    const QString localFile = QUrl(ready).toLocalFile();
    QVERIFY(QFile::exists(localFile));
    QVERIFY(QFile::remove(localFile));
    QVERIFY(vm.heroSource().isEmpty());

    QVERIFY(QMetaObject::invokeMethod(&vm, "onPollTimeout", Qt::DirectConnection));
    QVERIFY(vm.heroSource().isEmpty());

    QFile logFile(logPath);
    QVERIFY(logFile.open(QIODevice::ReadOnly));
    const QStringList lines = QString::fromLatin1(logFile.readAll())
                                  .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QVERIFY(!lines.isEmpty());
    QVERIFY(lines.last().contains(QStringLiteral("today-hero")));
    QVERIFY(lines.last().contains(QFileInfo(localFile).fileName()));
}

void TstTodayViewModel::attachPutsEachDayDateInLookup()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptEmptyArtworks(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= 1);
    vm.selectNextDay();
    vm.selectNextDay();
    vm.selectNextDay();

    auto datesFromCalls = [&fake]() {
        QSet<QString> dates;
        for (const ArtworkCall &call : fake.calls()) {
            if (call.method != QStringLiteral("GET") || call.url.path() != kDaysPath)
                continue;
            const QString filter = QUrlQuery(call.url).queryItemValue(QStringLiteral("filter"));
            const QRegularExpression re(QStringLiteral("date ~ \"([0-9-]+)\""));
            const QRegularExpressionMatch match = re.match(filter);
            if (match.hasMatch())
                dates.insert(match.captured(1));
        }
        return dates;
    };
    QTRY_VERIFY(datesFromCalls().contains(QStringLiteral("2026-09-28")));
    QTRY_VERIFY(datesFromCalls().contains(QStringLiteral("2026-10-01")));
    auto lastDaysFilter = [&fake]() {
        QString lastFilter;
        for (const ArtworkCall &call : fake.calls()) {
            if (call.method == QStringLiteral("GET") && call.url.path() == kDaysPath)
                lastFilter = QUrlQuery(call.url).queryItemValue(QStringLiteral("filter"));
        }
        return lastFilter;
    };
    QTRY_VERIFY(lastDaysFilter().contains(QStringLiteral("place_name = \"Atlantic crossing\"")));
    QTRY_VERIFY(lastDaysFilter().contains(QStringLiteral("date ~ \"2026-10-01\"")));
}

void TstTodayViewModel::seaDayHeroDoesNotKeepPreviousPort()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\","
                    "\"image\":\"card.webp\",\"image_sha256\":\"abc\","
                    "\"width\":1080,\"height\":720}]}"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    QTRY_COMPARE(channel.portName(), QStringLiteral("Halifax"));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    QVERIFY(vm.heroSource().contains(QStringLiteral("halifax")));

    scriptEmptyArtworks(fake);
    vm.selectPrevDay();
    QTRY_COMPARE(channel.portName(), QStringLiteral("Atlantic"));
    QTRY_COMPARE(channel.subjectKey(), QStringLiteral("days:/atlantic"));
    QVERIFY(!vm.heroSource().contains(QStringLiteral("halifax")));
    QVERIFY(!vm.heroSource().contains(QStringLiteral("canada-halifax")));
}

void TstTodayViewModel::pollReadyPrefetchesOtherDays()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\","
                    "\"image\":\"card.webp\",\"image_sha256\":\"abc\","
                    "\"width\":1080,\"height\":720}]}"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.setPollIntervalMs(1);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    QCOMPARE(vm.artworkState(), QStringLiteral("ready"));
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kArtworksPath) >= 11);
}

void TstTodayViewModel::pollTimerReadyPrefetchesOtherDays()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"requested\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]}"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.setPollIntervalMs(20);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kArtworksPath) >= 1);
    const int afterAttach = fake.count(QStringLiteral("GET"), kArtworksPath);
    const int daysAfter = fake.count(QStringLiteral("GET"), kDaysPath);

    ArtworkReply ready;
    ready.status = 200;
    ready.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\","
        "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\","
        "\"image\":\"card.webp\",\"image_sha256\":\"abc\","
        "\"width\":1080,\"height\":720}]}");
    fake.scriptOnce(QStringLiteral("GET"), kArtworksPath, ready);

    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kArtworksPath) > afterAttach);
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= daysAfter);
}

void TstTodayViewModel::pollTimerClearedChannelDoesNotCrash()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"requested\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]}"));

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    channel.setPollIntervalMs(10);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));

    ArtworkReply ready;
    ready.status = 200;
    ready.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\","
        "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\","
        "\"image\":\"card.webp\"}]}");
    fake.scriptOnce(QStringLiteral("GET"), kArtworksPath, ready);

    vm.setTripRepository(wrap(nullptr));
    QTest::qWait(40);

    vm.setTripRepository(wrap(&m_fixture));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
    vm.setArtworkChannel(nullptr);
    QTest::qWait(40);
    QCOMPARE(vm.artworkState(), QStringLiteral("idle"));
}

void TstTodayViewModel::heroSourceRejectsRemoteAndMissingCache()
{
    QVERIFY(m_fixture.loadManifest(
        QStringLiteral(":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json")));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    const QString bundle = vm.heroSource();
    QVERIFY(bundle.startsWith(QStringLiteral("qrc:")));

    vm.setCacheFileUrl(QStringLiteral("http://artwork-channel.test/card.webp"));
    QCOMPARE(vm.heroSource(), bundle);
    QVERIFY(!vm.heroSource().contains(QStringLiteral("http://")));

    vm.setCacheFileUrl(QStringLiteral("https://artwork-channel.test/card.webp"));
    QCOMPARE(vm.heroSource(), bundle);

    vm.setCacheFileUrl(QStringLiteral("file:///sadf1sakj/no-such-cache.webp"));
    QCOMPARE(vm.heroSource(), bundle);
}

void TstTodayViewModel::heroSourceStripsAFileUrlQtCannotMap()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    const QString bundle = vm.heroSource();
    QVERIFY(bundle.startsWith(QStringLiteral("qrc:")));

    vm.setCacheFileUrl(QStringLiteral("file://"));
    QCOMPARE(vm.heroSource(), bundle);
    vm.setCacheFileUrl(QStringLiteral("file://remote.example/missing-plate.webp"));
    QCOMPARE(vm.heroSource(), bundle);
    vm.setCacheFileUrl(QStringLiteral("file:not-a-path"));
    QCOMPARE(vm.heroSource(), bundle);
}

void TstTodayViewModel::heroSourceAcceptsBareLocalPath()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    const QString path = writeTempCacheFile();
    QVERIFY(!path.isEmpty());
    vm.setCacheFileUrl(path);
    QCOMPARE(vm.heroSource(), QUrl::fromLocalFile(path).toString());
    QFile::remove(path);
}

void TstTodayViewModel::heroSourceEmptyOnLiveChannelWhenCacheEmpty()
{
    QVERIFY(m_fixture.loadManifest(
        QStringLiteral(":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json")));

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptEmptyArtworks(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    QTRY_VERIFY(vm.heroSource().isEmpty());
    QVERIFY(!vm.heroSource().contains(QStringLiteral("day4-halifax")));
    QVERIFY(!vm.heroSource().startsWith(QStringLiteral("qrc:")));
}

void TstTodayViewModel::heroSourceEmptyWhenTpUrlSetAndCacheEmpty()
{
    QVERIFY(m_fixture.loadManifest(
        QStringLiteral(":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json")));

    qputenv("TP_URL", "http://artwork-channel.test");
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QVERIFY(vm.heroSource().isEmpty());
    QVERIFY(!vm.heroSource().contains(QStringLiteral("day4-halifax")));
    qunsetenv("TP_URL");
}

void TstTodayViewModel::duplicateSettersDoNotRetrigger()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setBaseUrl(kTestHost);
    const QString path = writeTempCacheFile();
    QVERIFY(!path.isEmpty());
    const QString fileUrl = QUrl::fromLocalFile(path).toString();
    vm.setCacheFileUrl(fileUrl);
    vm.setCacheFileUrl(fileUrl);
    vm.setArtworkState(QStringLiteral("failed"));
    vm.setArtworkState(QStringLiteral("failed"));
    QFile::remove(path);
}

void TstTodayViewModel::pollTimeoutNoChannelIsQuiet()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.artworkState(), QStringLiteral("idle"));
    QVERIFY(QMetaObject::invokeMethod(&vm, "onPollTimeout", Qt::DirectConnection));
    QCOMPARE(vm.artworkState(), QStringLiteral("idle"));
}

void TstTodayViewModel::pollTimeoutWhileRequestingTicks()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\","
                    "\"country\":\"Canada\",\"place_name\":\"Halifax\"}]}"));
    TpSegmentScript::scriptNone(fake);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"requested\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]}"));

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    channel.setPollIntervalMs(60000);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
    const int before = fake.count(QStringLiteral("GET"), kArtworksPath);
    QVERIFY(before >= 1);

    QVERIFY(QMetaObject::invokeMethod(&vm, "onPollTimeout", Qt::DirectConnection));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("requesting"));
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kArtworksPath) > before);
    QCOMPARE(vm.artworkState(), QStringLiteral("requesting"));
}

void TstTodayViewModel::pollTimeoutWhenReadyPrefetches()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\","
                    "\"image\":\"card.webp\",\"image_sha256\":\"abc\","
                    "\"width\":1080,\"height\":720}]}"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());

    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.setPollIntervalMs(60000);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));
    QTRY_COMPARE(channel.artworkState(), QStringLiteral("ready"));
    const int daysBefore = fake.count(QStringLiteral("GET"), kDaysPath);
    QVERIFY(daysBefore >= 1);

    QVERIFY(QMetaObject::invokeMethod(&vm, "onPollTimeout", Qt::DirectConnection));
    QCOMPARE(channel.artworkState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), daysBefore);
    QCOMPARE(vm.artworkState(), QStringLiteral("ready"));
}

void TstTodayViewModel::skinChangeRefreshesOccasionColors()
{
    TodayViewModel empty(nullptr);
    SkinController *skin = SkinController::instance();
    const QString before = skin->skinId();
    skin->cycle();
    QCOMPARE(empty.occasions()->rowCount(), 0);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));
    QAbstractItemModel *model = vm.occasions();
    QVERIFY(model->rowCount() > 0);

    QSignalSpy spy(model, &QAbstractItemModel::dataChanged);
    skin->cycle();
    QVERIFY(spy.count() >= 1);
    skin->setSkin(before);
}

void TstTodayViewModel::postcardCaptionPrefersChannelCache()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]}"));
    TpSegmentScript::scriptNone(fake);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/captions/records"), 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
                    "\"text\":\"We sat on the rail.\"}]}"));
    QTemporaryDir tmp;
    AssetChannel captions(fake, kCaptionDescriptor);
    captions.setCacheRoot(tmp.path());
    qputenv("TP_ARTWORK_PASSWORD", "secret");
    TodayViewModel vm(nullptr);
    vm.setCaptionChannel(&captions);
    vm.setCaptionChannel(&captions);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));
    QTRY_COMPARE(vm.postcardCaption(), QStringLiteral("We sat on the rail."));
    qunsetenv("TP_ARTWORK_PASSWORD");
}

void TstTodayViewModel::captionChannelEnsurePollAndEnv()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]}"));
    TpSegmentScript::scriptNone(fake);
    ArtworkReply empty;
    empty.status = 200;
    empty.body = QByteArrayLiteral("{\"items\":[]}");
    fake.scriptOnce(QStringLiteral("GET"),
                    QStringLiteral("/api/collections/captions/records"), empty);
    scriptReply(fake, QStringLiteral("POST"),
                QStringLiteral("/api/collections/captions/records"), 201,
                QByteArrayLiteral("{\"id\":\"c-new\",\"status\":\"requested\"}"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/captions/records"), 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c-new\",\"status\":\"approved\",\"role\":\"hero\","
                    "\"text\":\"We sat on the rail.\"}]}"));

    qputenv("TP_ARTWORK_EMAIL", "override@tripplanner.local");
    qputenv("TP_ARTWORK_PASSWORD", "env-secret");
    QTemporaryDir tmp;
    AssetChannel captions(fake, kCaptionDescriptor);
    captions.setPollIntervalMs(1);
    captions.setCacheRoot(tmp.path());
    TodayViewModel vm(nullptr);
    vm.setCaptionChannel(&captions);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));
    QTRY_COMPARE(vm.postcardCaption(), QStringLiteral("We sat on the rail."));
    qunsetenv("TP_ARTWORK_EMAIL");
    qunsetenv("TP_ARTWORK_PASSWORD");
}

void TstTodayViewModel::captionPasswordComesFromAssetChannel()
{
    FakeArtworkTransport artFake;
    FakeArtworkTransport capFake;
    scriptAuthOk(capFake);
    scriptReply(capFake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]}"));
    TpSegmentScript::scriptNone(capFake);
    scriptReply(capFake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/captions/records"), 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
                    "\"text\":\"We sat on the rail.\"}]}"));
    AssetChannel art(artFake, kArtworkDescriptor);
    art.setPassword(QStringLiteral("secret"));
    QTemporaryDir tmp;
    AssetChannel captions(capFake, kCaptionDescriptor);
    captions.setCacheRoot(tmp.path());
    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&art);
    vm.setCaptionChannel(&captions);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));
    QTRY_COMPARE(vm.postcardCaption(), QStringLiteral("We sat on the rail."));
}

// ---------------------------------------------------------------------------
// Brief 10 PR 4 - seam 5. Today reads one repository. Every case below drives a
// fake ITripRepository: no channel, no transport, no cache file.
// ---------------------------------------------------------------------------

namespace {

// app-spec 5.2 chips, built from code points so this file stays ASCII and no
// compiler codepage guess can change what is compared.
QString offlineChip()
{
    return QString(QChar(0x26C5)) + QLatin1String(" off");
}

QString failedChip()
{
    return QString(QChar(0x26A0));
}

int chromeTokens(const QString &text)
{
    return text.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts).size();
}

/// The Halifax day as a repository already tagged it. The label stays set on
/// purpose: only the source tag may empty the banner (K10).
TripData overlayHalifax()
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

TripData overlayDay(const QDate &date, int number, const QString &title)
{
    TripData day;
    day.date = date;
    day.dayNumber = number;
    day.portTitle = title;
    day.dayKind = QStringLiteral("port");
    return day;
}

/// Counts the calls the ViewModel is forbidden to make on a repaint or a swipe.
class CountingTripRepository : public FakeTripRepository
{
public:
    void refresh() override
    {
        ++refreshCalls;
        FakeTripRepository::refresh();
    }

    bool selectDate(QDate date) override
    {
        ++selectDateCalls;
        return FakeTripRepository::selectDate(date);
    }

    int refreshCalls{0};
    int selectDateCalls{0};
};

} // namespace

void TstTodayViewModel::liveSourceNamesTheShipEmptiesTheBannerAndKeepsTheChipSilent()
{
    CountingTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisible(overlayHalifax());
    repo.setState(SyncState::Ready);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);

    QCOMPARE(vm.journalLine(), QStringLiteral("Norwegian Escape %1 day 3 of 17")
                                   .arg(QChar(0x00B7)));
    QCOMPARE(chromeTokens(vm.journalLine()), 7); // K24
    QVERIFY(vm.fixtureBanner().isEmpty());       // K10
    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, September 28"));
    QCOMPARE(vm.stampPlace(), QStringLiteral("HALIFAX"));
    QCOMPARE(vm.stampRegion(), QStringLiteral("CANADA"));
    QCOMPARE(vm.stampDate(), QStringLiteral("28 SEP 2026"));
    QVERIFY(vm.syncChip().isEmpty()); // K5: nothing to say when the day is live
}

void TstTodayViewModel::lastGoodSourcePaintsTheOfflineChipOverTheSameRows()
{
    CountingTripRepository repo;
    repo.setSource(Source::LastGood);
    repo.setVisible(overlayHalifax());
    repo.setState(SyncState::Offline);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);

    // K5: stale rows stay on screen, and the chip says they are stale.
    QCOMPARE(chromeTokens(vm.journalLine()), 7);
    QCOMPARE(vm.stampPlace(), QStringLiteral("HALIFAX"));
    QVERIFY(vm.fixtureBanner().isEmpty());
    QCOMPARE(vm.syncChip(), offlineChip());
}

void TstTodayViewModel::sourceNoneFallsBackToTheFixtureAndPaintsSyncFailed()
{
    CountingTripRepository repo;
    repo.setSource(Source::Fixture);
    repo.setVisible(overlayHalifax());
    repo.setState(SyncState::Failed);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);

    QCOMPARE(vm.fixtureBanner(), QStringLiteral("design fixture - not sync"));
    QCOMPARE(vm.syncChip(), failedChip());
}

void TstTodayViewModel::fixtureSourceKeepsTheBannerAndASilentChip()
{
    TodayViewModel vm(nullptr);
    vm.setTripRepository(wrap(&m_fixture));

    QCOMPARE(vm.fixtureBanner(), QStringLiteral("design fixture - not sync"));
    QVERIFY(vm.syncChip().isEmpty());
}

void TstTodayViewModel::checkingSourceStaysSilentWhileTheFetchRuns()
{
    CountingTripRepository repo;
    repo.setSource(Source::LastGood);
    repo.setVisible(overlayHalifax());
    repo.setState(SyncState::Checking);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);

    // The state table gives checking no chip: the fetch has not failed yet.
    QVERIFY(vm.syncChip().isEmpty());
}

void TstTodayViewModel::notifyAllStartsNoRefreshOnTheRepository()
{
    CountingTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisible(overlayHalifax());
    repo.setState(SyncState::Ready);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    repo.emitChanged();

    // K25 (2): ensure() belongs to the repository, never to a repaint.
    QCOMPARE(repo.refreshCalls, 0);
}

void TstTodayViewModel::swipeNextWalksTheRepositoryAndStartsNoRefreshOrHttp()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setPassword(QStringLiteral("secret"));

    CountingTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisible(overlayHalifax());
    repo.setDays({overlayDay(QDate(2026, 9, 26), 1, QStringLiteral("New York, USA")),
                  overlayHalifax(),
                  overlayDay(QDate(2026, 9, 29), 4, QStringLiteral("Sydney NS, Canada"))});

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setTripRepository(&repo);
    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, September 28"));
    const int before = fake.calls().size();

    vm.selectNextDay();

    // K25 (3): the pager walks the list. No refresh, no extra request.
    QCOMPARE(vm.dateLabel(), QStringLiteral("Tuesday, September 29"));
    QCOMPARE(repo.refreshCalls, 0);
    QCOMPARE(fake.calls().size(), before);
}

void TstTodayViewModel::occasionListFollowsTheRepositoryIncludingAnEmptyMiss()
{
    CountingTripRepository repo;
    TripData withEvents = overlayHalifax();
    Occasion breakfast;
    breakfast.time = QStringLiteral("7:30 AM");
    breakfast.name = QStringLiteral("Breakfast");
    withEvents.occasions = {breakfast};
    repo.setSource(Source::Live);
    repo.setVisible(withEvents);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    QCOMPARE(vm.occasions()->rowCount(), 1);

    // K14: a repository that cannot place the day answers with no events, and
    // Today paints that emptiness rather than the previous day's list.
    TripData missed = overlayHalifax();
    missed.occasions.clear();
    repo.setVisible(missed);
    repo.emitChanged();
    QCOMPARE(vm.occasions()->rowCount(), 0);
}

void TstTodayViewModel::nestedNotifyAllRepaintsAndStartsNoRefresh()
{
    CountingTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisible(overlayHalifax());
    repo.setState(SyncState::Ready);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);

    QSignalSpy occasions(&vm, &TodayViewModel::occasionsChanged);
    bool reentered = false;
    QObject::connect(&vm, &TodayViewModel::journalChanged, &vm, [&] {
        if (reentered)
            return;
        reentered = true;
        repo.emitChanged(); // K25 (4): re-entry is harmless; no flag guards it
    });

    repo.emitChanged();
    QVERIFY(reentered);
    QVERIFY2(occasions.count() >= 2,
             "a re-entrancy flag would have swallowed the nested repaint");
    QCOMPARE(repo.refreshCalls, 0);
    QCOMPARE(vm.stampPlace(), QStringLiteral("HALIFAX"));
}

// ---------------------------------------------------------------------------
// Brief 10 PR 5 - seam 7. Artwork and captions key off the repository, not the
// fixture JSON. The repository has already applied the K5 source order, so the
// ViewModel asks visibleDay() and days() and never asks which source answered.
// ---------------------------------------------------------------------------

namespace {

/// A projected server row. portTitle is composed the way K11 composes it.
DayRow liveRow(const QDate &date, const QString &kind, const QString &port,
               const QString &country, int number)
{
    DayRow row;
    row.date = date;
    row.kind = kind;
    row.portName = port;
    row.country = country;
    if (!port.isEmpty()) {
        row.portTitle = country.isEmpty() ? port
                                          : port + QStringLiteral(", ") + country;
    }
    row.dayNumber = number;
    return row;
}

/// What TripData still says while the repository serves a live row. The two
/// diverge on purpose: visibleDay() is the domain answer for the day, and a
/// repository may leave the display struct parked on a fixture day (that is
/// exactly what DayTripRepository does with the fixture's own day list). The
/// ViewModel must key the channels off the domain answer.
TripData parkedFixtureDay(const QDate &date, const QString &title)
{
    TripData day;
    day.label = QStringLiteral("design fixture - not sync");
    day.shipShortName = QStringLiteral("Escape");
    day.dayCount = 17;
    day.date = date;
    day.dayKind = QStringLiteral("sea");
    day.portTitle = title;
    return day;
}

/// Every value the artwork or caption channel put in a days filter, by field.
QSet<QString> daysFilterValues(const FakeArtworkTransport &fake, const QString &field)
{
    QSet<QString> values;
    const QRegularExpression re(field + QStringLiteral(" [~=] \"([^\"]*)\""));
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method != QStringLiteral("GET") || call.url.path() != kDaysPath)
            continue;
        const QString filter =
            QUrlQuery(call.url).queryItemValue(QStringLiteral("filter"));
        QRegularExpressionMatchIterator it = re.globalMatch(filter);
        while (it.hasNext())
            values.insert(it.next().captured(1));
    }
    return values;
}

void scriptCaptionRound(FakeArtworkTransport &fake)
{
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]}"));
    TpSegmentScript::scriptNone(fake);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/captions/records"), 200,
                QByteArrayLiteral("{\"items\":[]}"));
    scriptReply(fake, QStringLiteral("POST"),
                QStringLiteral("/api/collections/captions/records"), 201,
                QByteArrayLiteral("{\"id\":\"c-new\",\"status\":\"requested\"}"));
}

const QString kTripsPath = QStringLiteral("/api/collections/trips/records");

QJsonObject identityDayJson(const QString &id, const QString &date, const QString &kind,
                            const QString &port, const QString &country)
{
    QJsonObject day;
    day.insert(QStringLiteral("id"), id);
    day.insert(QStringLiteral("date"), date);
    day.insert(QStringLiteral("kind"), kind);
    day.insert(QStringLiteral("place_name"), port);
    day.insert(QStringLiteral("country"), country);
    day.insert(QStringLiteral("scope"), QStringLiteral("scope-escape"));
    day.insert(QStringLiteral("segment_time_offset_min"), 0);
    return day;
}

QByteArray identityListBody(const QJsonArray &items)
{
    QJsonObject body;
    body.insert(QStringLiteral("page"), 1);
    body.insert(QStringLiteral("perPage"), 50);
    body.insert(QStringLiteral("totalPages"), 1);
    body.insert(QStringLiteral("totalItems"), items.size());
    body.insert(QStringLiteral("items"), items);
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

/// A live calendar that is not the fixture calendar: Reykjavik appears only on
/// the server, and 2026-10-05 carries the seed's empty port (K12).
void scriptIdentityCalendar(FakeArtworkTransport &fake)
{
    scriptAuthOk(fake);
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip-escape"));
    trip.insert(QStringLiteral("ship"), QStringLiteral("Norwegian Escape"));
    trip.insert(QStringLiteral("reservation"), QStringLiteral("65851725"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    trip.insert(QStringLiteral("end"), QStringLiteral("2026-10-12"));
    QJsonArray trips;
    trips.append(trip);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, identityListBody(trips));

    QJsonArray days;
    days.append(identityDayJson(QStringLiteral("day-03"), QStringLiteral("2026-09-28"),
                                QStringLiteral("port"), QStringLiteral("Halifax"),
                                QStringLiteral("Canada")));
    days.append(identityDayJson(QStringLiteral("day-05"), QStringLiteral("2026-09-30"),
                                QStringLiteral("port"), QStringLiteral("Reykjavik"),
                                QStringLiteral("Iceland")));
    days.append(identityDayJson(QStringLiteral("day-10"), QStringLiteral("2026-10-05"),
                                QStringLiteral("sea"), QString(), QString()));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, identityListBody(days));
    TpSegmentScript::scriptNone(fake);
}

} // namespace

void TstTodayViewModel::liveVisibleDayKeysArtworkAndCaption()
{
    FakeArtworkTransport artFake;
    scriptAuthOk(artFake);
    scriptHalifaxAndSydneyDays(artFake);
    scriptEmptyArtworks(artFake);

    FakeArtworkTransport capFake;
    scriptCaptionRound(capFake);

    AssetChannel art(artFake, kArtworkDescriptor);
    art.setPassword(QStringLiteral("secret"));
    AssetChannel captions(capFake, kCaptionDescriptor);
    captions.setPassword(QStringLiteral("secret"));

    FakeTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisible(parkedFixtureDay(QDate(2026, 10, 5),
                                     QStringLiteral("Atlantic crossing")));
    repo.setVisibleRow(liveRow(QDate(2026, 9, 28), QStringLiteral("port"),
                               QStringLiteral("Halifax"), QStringLiteral("Canada"), 3));
    repo.setDayRows({liveRow(QDate(2026, 9, 28), QStringLiteral("port"),
                             QStringLiteral("Halifax"), QStringLiteral("Canada"), 3)});
    repo.setState(SyncState::Ready);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&art);
    vm.setCaptionChannel(&captions);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(&repo);

    // The composed live title reaches ArtworkChannel's last-comma parse (K11).
    QTRY_COMPARE(art.portName(), QStringLiteral("Halifax"));
    QCOMPARE(art.country(), QStringLiteral("Canada"));
    // The caption keys the repository's date, not the parked fixture date.
    QTRY_VERIFY(daysFilterValues(capFake, QStringLiteral("date"))
                    .contains(QStringLiteral("2026-09-28")));
    QVERIFY(!daysFilterValues(capFake, QStringLiteral("date"))
                 .contains(QStringLiteral("2026-10-05")));
}

void TstTodayViewModel::emptyLiveTitleIdlesArtworkAndStillKeysTheCaptionByDate()
{
    FakeArtworkTransport artFake;
    scriptAuthOk(artFake);
    scriptHalifaxAndSydneyDays(artFake);
    scriptEmptyArtworks(artFake);

    FakeArtworkTransport capFake;
    scriptCaptionRound(capFake);

    AssetChannel art(artFake, kArtworkDescriptor);
    art.setPassword(QStringLiteral("secret"));
    AssetChannel captions(capFake, kCaptionDescriptor);
    captions.setPassword(QStringLiteral("secret"));

    FakeTripRepository repo;
    repo.setSource(Source::Live);
    // Seed drift: the fixture still says Atlantic crossing on 2026-10-05.
    repo.setVisible(parkedFixtureDay(QDate(2026, 10, 5),
                                     QStringLiteral("Atlantic crossing")));
    repo.setVisibleRow(liveRow(QDate(2026, 10, 5), QStringLiteral("sea"),
                               QString(), QString(), 10));
    repo.setDayRows({liveRow(QDate(2026, 10, 5), QStringLiteral("sea"),
                             QString(), QString(), 10)});
    repo.setState(SyncState::Ready);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&art);
    vm.setCaptionChannel(&captions);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(&repo);

    // K12: an empty live title idles artwork. The client never re-invents the
    // fixture's Atlantic crossing on that day.
    QVERIFY(art.portName().isEmpty());
    QCOMPARE(art.artworkState(), QStringLiteral("idle"));
    QCOMPARE(artFake.count(QStringLiteral("GET"), kDaysPath), 0);
    QVERIFY(!daysFilterValues(artFake, QStringLiteral("place_name"))
                 .contains(QStringLiteral("Atlantic crossing")));
    // The caption is still keyed, by date (K12).
    QTRY_VERIFY(daysFilterValues(capFake, QStringLiteral("date"))
                    .contains(QStringLiteral("2026-10-05")));
}

void TstTodayViewModel::heroMemoryKeysThePortNameFromTheRepository()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\","
                    "\"image\":\"card.webp\",\"image_sha256\":\"abc\","
                    "\"width\":1080,\"height\":720}]}"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel art(fake, kArtworkDescriptor);
    art.setPassword(QStringLiteral("secret"));
    art.setCacheRoot(tmp.path());

    FakeTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisible(parkedFixtureDay(QDate(2026, 10, 5),
                                     QStringLiteral("Atlantic crossing")));
    repo.setVisibleRow(liveRow(QDate(2026, 9, 28), QStringLiteral("port"),
                               QStringLiteral("Halifax"), QStringLiteral("Canada"), 3));
    repo.setDayRows({liveRow(QDate(2026, 9, 28), QStringLiteral("port"),
                             QStringLiteral("Halifax"), QStringLiteral("Canada"), 3)});

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&art);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(&repo);

    // K27: the hero memory keys the day's portName. A fixture first-comma split
    // would key Atlantic crossing here and drop the Halifax plate on the floor.
    QTRY_COMPARE(art.artworkState(), QStringLiteral("ready"));
    QVERIFY(art.cachedFileUrl().startsWith(QStringLiteral("file:")));
    // The request went out on the repository's row, not the parked fixture day.
    QVERIFY(daysFilterValues(fake, QStringLiteral("place_name"))
                .contains(QStringLiteral("Halifax")));
    QVERIFY(!daysFilterValues(fake, QStringLiteral("place_name"))
                 .contains(QStringLiteral("Atlantic crossing")));
    // And the hero memory kept it, because it keys the same portName. A
    // fixture first-comma split would compare Atlantic crossing against the
    // channel's Halifax, miss, and drop the ready plate on the floor.
    QCOMPARE(vm.heroSource(), art.cachedFileUrl());
}

void TstTodayViewModel::liveHeroMissStaysEmptyAndNeverPicksAPlate()
{
    FakeTripRepository repo;
    repo.setSource(Source::Live);
    TripData parked = parkedFixtureDay(QDate(2026, 9, 28), QStringLiteral("Halifax, Canada"));
    parked.dayKind = QStringLiteral("port");
    repo.setVisible(parked);
    repo.setVisibleRow(liveRow(QDate(2026, 9, 28), QStringLiteral("port"),
                               QStringLiteral("Halifax"), QStringLiteral("Canada"), 3));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    // Idle: the plate tier still answers, so the guard below is not vacuous.
    QVERIFY(vm.heroSource().contains(QStringLiteral("plate_port.webp")));

    vm.setBaseUrl(kTestHost);
    // K27: configured channel plus no cache file is empty. resolveHero is not
    // consulted, so no day kind - live or fixture - can pick a plate here.
    QVERIFY(vm.heroSource().isEmpty());
}

void TstTodayViewModel::prefetchWalksTheRepositoryCalendarNotTheFixture()
{
    QTemporaryDir cacheDir;
    QVERIFY(cacheDir.isValid());

    FakeArtworkTransport idFake;
    scriptIdentityCalendar(idFake);
    AssetChannel identity(idFake, kDayIdentityDescriptor);
    identity.setBaseUrl(kTestHost);
    identity.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    identity.setPassword(QStringLiteral("secret"));
    identity.setCacheRoot(cacheDir.path());
    identity.setLiveDateOverride(QDate(2026, 9, 28));

    FakeArtworkTransport artFake;
    scriptAuthOk(artFake);
    scriptHalifaxAndSydneyDays(artFake);
    scriptLivePostcard(artFake);
    AssetChannel art(artFake, kArtworkDescriptor);
    art.setPassword(QStringLiteral("secret"));

    FixtureRepository fixtureRepo(&m_fixture);
    DayTripRepository repo(&fixtureRepo, &identity);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&art);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(&repo);

    QTRY_COMPARE(art.portName(), QStringLiteral("Halifax"));
    // Reykjavik exists only on the server, so a fixture-keyed walk can never
    // ask for it; Ponta Delgada exists only in the fixture, so a live-keyed
    // walk never does.
    QTRY_VERIFY(daysFilterValues(artFake, QStringLiteral("place_name"))
                    .contains(QStringLiteral("Reykjavik")));
    QVERIFY(!daysFilterValues(artFake, QStringLiteral("place_name"))
                 .contains(QStringLiteral("Ponta Delgada")));
    // K12 on the prefetch path: the empty 2026-10-05 title is skipped, and the
    // fixture's Atlantic crossing is not written over it.
    QVERIFY(!daysFilterValues(artFake, QStringLiteral("date"))
                 .contains(QStringLiteral("2026-10-05")));
}

void TstTodayViewModel::prefetchRewalksWhenTheLiveCalendarLands()
{
    QTemporaryDir cacheDir;
    QVERIFY(cacheDir.isValid());

    FakeArtworkTransport idFake;
    idFake.setAutoDeliver(false);
    scriptIdentityCalendar(idFake);
    AssetChannel identity(idFake, kDayIdentityDescriptor);
    identity.setBaseUrl(kTestHost);
    identity.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    identity.setPassword(QStringLiteral("secret"));
    identity.setCacheRoot(cacheDir.path());
    identity.setLiveDateOverride(QDate(2026, 9, 28));

    FakeArtworkTransport artFake;
    scriptAuthOk(artFake);
    scriptHalifaxAndSydneyDays(artFake);
    scriptLivePostcard(artFake);
    AssetChannel art(artFake, kArtworkDescriptor);
    art.setPassword(QStringLiteral("secret"));

    FixtureRepository fixtureRepo(&m_fixture);
    DayTripRepository repo(&fixtureRepo, &identity);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&art);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(&repo);

    // First paint is the fixture: the fixture calendar is what gets walked.
    QTRY_VERIFY(daysFilterValues(artFake, QStringLiteral("place_name"))
                    .contains(QStringLiteral("Ponta Delgada")));
    QVERIFY(!daysFilterValues(artFake, QStringLiteral("place_name"))
                 .contains(QStringLiteral("Reykjavik")));

    // The live list lands. A prefetch that only remembers "already walked once"
    // would leave every later day keyed to the fixture for the whole session.
    idFake.setAutoDeliver(true);
    idFake.deliverAll();
    QTRY_COMPARE(repo.source(), Source::Live);
    QTRY_VERIFY(daysFilterValues(artFake, QStringLiteral("place_name"))
                    .contains(QStringLiteral("Reykjavik")));
}

void TstTodayViewModel::fixtureSourceStillKeysTheFixturePortTitleAndDate()
{
    FakeArtworkTransport artFake;
    scriptAuthOk(artFake);
    scriptHalifaxAndSydneyDays(artFake);
    scriptLivePostcard(artFake);

    FakeArtworkTransport capFake;
    scriptCaptionRound(capFake);

    AssetChannel art(artFake, kArtworkDescriptor);
    art.setPassword(QStringLiteral("secret"));
    AssetChannel captions(capFake, kCaptionDescriptor);
    captions.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&art);
    vm.setCaptionChannel(&captions);
    vm.setBaseUrl(kTestHost);
    vm.setTripRepository(wrap(&m_fixture));

    // K7: with no live rows the fixture is still the key, unchanged by PR 5.
    QTRY_COMPARE(art.portName(), QStringLiteral("Halifax"));
    QCOMPARE(art.country(), QStringLiteral("Canada"));
    QTRY_VERIFY(daysFilterValues(capFake, QStringLiteral("date"))
                    .contains(QStringLiteral("2026-09-28")));
    QTRY_VERIFY(daysFilterValues(artFake, QStringLiteral("place_name"))
                    .contains(QStringLiteral("Ponta Delgada")));
}

void TstTodayViewModel::verifyUiSaysKeysNoLongerComeFromTheFixtureJson()
{
    QFile gate(QStringLiteral(TP_REPO_ROOT) + QStringLiteral("/tools/verify-ui.ps1"));
    QVERIFY(gate.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString body = QString::fromUtf8(gate.readAll());
    QVERIFY2(body.contains(QStringLiteral(
                 "artwork and caption keys no longer come from this JSON")),
             "verify-ui must say the fixture is the miss path for the keys");
}

// ---------------------------------------------------------------------------
// Brief 11 PR 3 - seam 3. Today paints the diary the repository already
// resolved. The ViewModel holds no diary channel, calls no ensureDay(), starts
// no timer and issues no request: paintDiary() runs on changed() and nothing
// else. K5 keeps another day's rows off the screen, K13 keeps the first frame
// off the network, K21 keeps the five look-lock rows, and K22 decides which row
// stays open across a repaint.
// ---------------------------------------------------------------------------

namespace {

const QString kDiaryDayId = QStringLiteral("day-03");

/// The Brief 05 port template as the mapper hands it to the repository: six
/// rows, ids and raw starts intact, `critical` derived from the row's kind AND
/// the day's all-aboard rather than authored (K10). Deliberately fed in list
/// order, not clock order, so the Brief 05 K13 sort is what puts Ashore /
/// tender first. Every row carries the day's all_aboard because the value is
/// day-level; the two `transit` rows differ only in their end, which is what
/// picks the return-to-ship row out as the one red row.
QVector<Occasion> seedPortRows()
{
    QVector<OccasionMapper::OccasionDraft> drafts;
    const auto add = [&drafts](const QString &id, const QString &start,
                               const QString &label, const QString &kind,
                               const QString &dressCode, const QString &end = QString()) {
        OccasionMapper::OccasionDraft draft;
        draft.id = id;
        draft.dayId = kDiaryDayId;
        draft.start = start;
        draft.end = end;
        draft.label = label;
        draft.kind = kind;
        draft.dressCode = dressCode;
        draft.allAboard = QStringLiteral("16:30");
        drafts.append(draft);
    };
    add(QStringLiteral("o-dinner"), QStringLiteral("18:30"),
        QStringLiteral("Dinner onboard"), QStringLiteral("dinner"),
        QStringLiteral("smart casual"));
    add(QStringLiteral("o-return"), QStringLiteral("15:00"),
        QStringLiteral("Return to ship"), QStringLiteral("transit"),
        QStringLiteral("casual"), QStringLiteral("16:30"));
    add(QStringLiteral("o-ashore"), QStringLiteral("08:00"),
        QStringLiteral("Ashore / tender"), QStringLiteral("transit"),
        QStringLiteral("casual"), QStringLiteral("09:00"));
    add(QStringLiteral("o-show"), QStringLiteral("20:30"),
        QStringLiteral("Evening entertainment"), QStringLiteral("show"),
        QStringLiteral("smart casual"));
    add(QStringLiteral("o-excursion"), QStringLiteral("09:00"),
        QStringLiteral("Port time / excursion"), QStringLiteral("excursion"),
        QStringLiteral("casual"));
    add(QStringLiteral("o-lunch"), QStringLiteral("12:00"),
        QStringLiteral("Lunch ashore"), QStringLiteral("meal"),
        QStringLiteral("casual"));
    return OccasionMapper::mapOccasions(drafts);
}

int rowOfName(QAbstractItemModel *model, const QString &name)
{
    const int role = model->roleNames().key("name");
    for (int i = 0; i < model->rowCount(); ++i) {
        if (model->data(model->index(i, 0), role).toString() == name)
            return i;
    }
    return -1;
}

QVariant roleAt(QAbstractItemModel *model, int row, const char *role)
{
    return model->data(model->index(row, 0), model->roleNames().key(role));
}

/// A leftover last-good file written through the descriptor's own store, so the
/// test never invents a second on-disk shape (K16).
void writeLeftoverDiaryCache(const QString &root)
{
    QJsonObject item;
    item.insert(QStringLiteral("id"), QStringLiteral("o-ashore"));
    item.insert(QStringLiteral("day"), kDiaryDayId);
    item.insert(QStringLiteral("label"), QStringLiteral("Ashore / tender"));
    item.insert(QStringLiteral("kind"), QStringLiteral("transit"));
    item.insert(QStringLiteral("start"), QStringLiteral("08:00"));
    item.insert(QStringLiteral("dress_code"), QStringLiteral("casual"));
    QJsonArray items;
    items.append(item);
    QVERIFY(kOccasionDescriptor.occasions.cacheWrite(
        root, QStringLiteral("2026-09-28"), kDiaryDayId, items));
}

/// The subject key reaches the wire either in a list filter or in a create
/// body, so both halves of the call are searched.
bool sawSubjectKey(const FakeArtworkTransport &fake, const QString &key)
{
    for (const ArtworkCall &call : fake.calls()) {
        if (QString::fromUtf8(call.json).contains(key)
            || QUrl::fromPercentEncoding(call.url.toString().toUtf8()).contains(key))
            return true;
    }
    return false;
}

QString viewModelSource(const QString &file)
{
    QFile source(QStringLiteral(TP_REPO_ROOT) + QStringLiteral("/") + file);
    if (!source.open(QIODevice::ReadOnly | QIODevice::Text))
        return QString();
    return QString::fromUtf8(source.readAll());
}

} // namespace

void TstTodayViewModel::fixtureDiaryPaintsFiveHalifaxRowsAndTheGardenCafeSheet()
{
    TodayViewModel vm(nullptr);
    ITripRepository *repo = wrap(&m_fixture);
    vm.setTripRepository(repo);

    // Look-lock and idle tests keep the Halifax fixture rows (ship program,
    // no invented personal events), and the fixture is the source the
    // repository names for them (K5 date match).
    QCOMPARE(repo->occasionSource(), QStringLiteral("fixture"));
    QCOMPARE(repo->occasionState(), QStringLiteral("idle"));
    QCOMPARE(vm.occasions()->rowCount(), 4);
    QCOMPARE(roleAt(vm.occasions(), 0, "name").toString(), QStringLiteral("Breakfast"));
    QCOMPARE(roleAt(vm.occasions(), 1, "name").toString(), QStringLiteral("Off the ship"));
    QCOMPARE(roleAt(vm.occasions(), 2, "name").toString(), QStringLiteral("Back aboard"));
    QCOMPARE(roleAt(vm.occasions(), 3, "name").toString(), QStringLiteral("Dinner"));

    vm.setSelectedOccasion(0);
    QVERIFY2(vm.detailBody().contains(QStringLiteral("Garden Cafe")),
             "the fixture sheet keeps its authored prose on the miss path");
    QVERIFY(vm.syncChip().isEmpty()); // an idle diary has nothing to report
}

void TstTodayViewModel::anIdleDiaryWithALeftoverCacheFileStillPaintsTheFixtureFive()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString root = QDir(dir.path()).filePath(QStringLiteral("occasions"));
    writeLeftoverDiaryCache(root);

    // No base url and no password: the whole stack is idle (K13). The leftover
    // file is exactly the one a prior configured run would have left behind.
    FakeArtworkTransport fake;
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel diary(fake, kOccasionDescriptor);
    diary.setCacheRoot(root);

    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &identity, &diary);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);

    QCOMPARE(vm.occasions()->rowCount(), 4);
    QCOMPARE(roleAt(vm.occasions(), 2, "name").toString(), QStringLiteral("Back aboard"));
    QCOMPARE(repo.occasionState(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
    QVERIFY(vm.syncChip().isEmpty());
}

void TstTodayViewModel::aDateThatIsNotTheFixturePagePaintsNoRowsNotTheLastList()
{
    CountingTripRepository repo;
    repo.setSource(Source::LastGood);
    repo.setVisible(overlayHalifax());
    repo.setOccasionSource(QStringLiteral("lastGood"));
    repo.setOccasionRows(seedPortRows());

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    QCOMPARE(vm.occasions()->rowCount(), 6);

    // K5 / Brief 10 K14: the repository could not place this date, so Today
    // paints the emptiness rather than yesterday's list.
    repo.setVisible(overlayDay(QDate(2026, 9, 29), 4, QStringLiteral("Sydney NS, Canada")));
    repo.setOccasionSource(QStringLiteral("none"));
    repo.setOccasionRows({});
    repo.emitChanged();

    QCOMPARE(vm.occasions()->rowCount(), 0);
    QCOMPARE(vm.selectedOccasion(), -1);
    QCOMPARE(repo.refreshCalls, 0);
}

void TstTodayViewModel::lastGoodPaintsSixSeedRowsAndKeepsTheReturnRowRed()
{
    CountingTripRepository repo;
    repo.setSource(Source::LastGood);
    repo.setVisible(overlayHalifax());
    repo.setState(SyncState::Ready); // the day list is fine; only the diary is stale
    repo.setOccasionSource(QStringLiteral("lastGood"));
    repo.setOccasionState(QStringLiteral("offline"));
    repo.setOccasionRows(seedPortRows());

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);

    // K21: the live swap is intended - six seed rows replace the five fixture
    // ones, and the titles are the Brief 05 templates.
    QCOMPARE(vm.occasions()->rowCount(), 6);
    QCOMPARE(roleAt(vm.occasions(), 0, "name").toString(),
             QStringLiteral("Ashore / tender"));
    vm.setSelectedOccasion(0);
    QCOMPARE(vm.detailBody(), QStringLiteral("casual")); // K10 note fallback

    // K12: the raw start survives the map, because the artwork subject key is
    // built from "08:00" and never from "8:00 AM".
    const Occasion *first = static_cast<OccasionModel *>(vm.occasions())->at(0);
    QVERIFY(first);
    QCOMPARE(first->start, QStringLiteral("08:00"));
    QCOMPARE(first->dayId, kDiaryDayId);

    // K10: the return-to-ship row is promoted to All aboard and is still red.
    const int returnRow = rowOfName(vm.occasions(), QStringLiteral("All aboard"));
    QVERIFY(returnRow >= 0);
    const SkinTokens &tokens = SkinController::instance()->tokens();
    QCOMPARE(roleAt(vm.occasions(), returnRow, "critical").toBool(), true);
    QCOMPARE(roleAt(vm.occasions(), returnRow, "nameColor").value<QColor>(), tokens.penRed);
    QCOMPARE(roleAt(vm.occasions(), returnRow, "time").toString(), QStringLiteral("4:30 PM"));
    const int dinnerRow = rowOfName(vm.occasions(), QStringLiteral("Dinner onboard"));
    QCOMPARE(roleAt(vm.occasions(), dinnerRow, "critical").toBool(), false);
    // And it is the ONLY red row: the ashore leg shares kind `transit` but
    // ends at 09:00, not at the day's all-aboard, so the sheet paints it plain.
    const int ashoreRow = rowOfName(vm.occasions(), QStringLiteral("Ashore / tender"));
    QVERIFY(ashoreRow >= 0);
    QCOMPARE(roleAt(vm.occasions(), ashoreRow, "critical").toBool(), false);

    // K4: the rows are stale, and the chip says so even though the day list is
    // ready. One chip serves both channels.
    QCOMPARE(vm.syncChip(), offlineChip());
}

void TstTodayViewModel::anAnsweredEmptyDayPaintsNoRowsAndKeepsTheChipSilent()
{
    CountingTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisible(overlayHalifax());
    repo.setState(SyncState::Ready);
    repo.setOccasionSource(QStringLiteral("live"));
    repo.setOccasionState(QStringLiteral("ready"));
    repo.setOccasionRows(seedPortRows());

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    QCOMPARE(vm.occasions()->rowCount(), 6);

    // K4 case 2: the curator emptied the day and the server said so. That is an
    // answer, not a fault - no stale rows survive it, and no chip cries wolf.
    repo.setOccasionSource(QStringLiteral("empty"));
    repo.setOccasionState(QStringLiteral("empty"));
    repo.setOccasionRows({});
    repo.emitChanged();

    QCOMPARE(vm.occasions()->rowCount(), 0);
    QVERIFY(vm.syncChip().isEmpty());
}

void TstTodayViewModel::aLiveDiaryThatGoesOfflineKeepsItsRowsAndPaintsTheChip()
{
    CountingTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisible(overlayHalifax());
    repo.setState(SyncState::Ready);
    repo.setOccasionSource(QStringLiteral("live"));
    repo.setOccasionState(QStringLiteral("ready"));
    repo.setOccasionRows(seedPortRows());

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    QVERIFY(vm.syncChip().isEmpty());

    // K4 case 1: the transport failed, so the painted rows stay and the chip
    // appears. Falling back to the five fixture rows here would be a lie.
    repo.setOccasionSource(QStringLiteral("lastGood"));
    repo.setOccasionState(QStringLiteral("offline"));
    repo.emitChanged();
    QCOMPARE(vm.occasions()->rowCount(), 6);
    QCOMPARE(vm.syncChip(), offlineChip());

    repo.setOccasionState(QStringLiteral("failed"));
    repo.emitChanged();
    QCOMPARE(vm.occasions()->rowCount(), 6);
    QCOMPARE(vm.syncChip(), failedChip());
}

void TstTodayViewModel::aSameDayRefreshKeepsTheSelectedOccasionById()
{
    CountingTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisible(overlayHalifax());
    repo.setOccasionSource(QStringLiteral("live"));
    repo.setOccasionRows(seedPortRows());

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    const int returnRow = rowOfName(vm.occasions(), QStringLiteral("All aboard"));
    QCOMPARE(returnRow, 3);
    vm.setSelectedOccasion(returnRow);
    QCOMPARE(vm.detailName(), QStringLiteral("All aboard"));

    // K22: a silent 60 s refresh must not close an open sheet. The curator
    // cancelled the excursion, so the kept row moves up one index - the ViewModel
    // follows the id, not the index.
    QVector<Occasion> fewer = seedPortRows();
    fewer.removeAt(1);
    repo.setOccasionRows(fewer);
    repo.emitChanged();

    QCOMPARE(vm.occasions()->rowCount(), 5);
    QCOMPARE(vm.selectedOccasion(), 2);
    QCOMPARE(vm.detailName(), QStringLiteral("All aboard"));
}

void TstTodayViewModel::aVisibleDayChangeResetsTheSelection()
{
    CountingTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisible(overlayHalifax());
    repo.setOccasionSource(QStringLiteral("live"));
    repo.setOccasionRows(seedPortRows());

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    vm.setSelectedOccasion(3);
    QSignalSpy selection(&vm, &TodayViewModel::selectedOccasionChanged);

    // K22: a new day closes the sheet, even though every id still exists.
    repo.setVisible(overlayDay(QDate(2026, 9, 29), 4, QStringLiteral("Sydney NS, Canada")));
    repo.emitChanged();

    QCOMPARE(vm.selectedOccasion(), -1);
    QCOMPARE(selection.count(), 1);
    QVERIFY(vm.detailName().isEmpty());
}

void TstTodayViewModel::aLiveReplaceOfFixtureRowsResetsTheSelection()
{
    CountingTripRepository repo;
    repo.setSource(Source::Fixture);
    repo.setVisible(overlayHalifax());
    repo.setOccasionSource(QStringLiteral("fixture"));
    repo.setOccasionRows(m_fixture.data().occasions);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    QCOMPARE(vm.occasions()->rowCount(), 4);
    vm.setSelectedOccasion(0);
    QCOMPARE(vm.detailName(), QStringLiteral("Breakfast"));

    // K22 last leg: fixture rows carry no id, so nothing identifies the open
    // sheet across the swap and the selection resets rather than landing on
    // whatever seed row happens to sit at index 0.
    repo.setOccasionSource(QStringLiteral("live"));
    repo.setOccasionRows(seedPortRows());
    repo.emitChanged();

    QCOMPARE(vm.occasions()->rowCount(), 6);
    QCOMPARE(vm.selectedOccasion(), -1);
}

void TstTodayViewModel::aKeptSelectionReEnsuresItsOwnOccasionArt()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    AssetChannel channel(fake, kArtworkDescriptor);
    channel.setBaseUrl(QStringLiteral("http://artwork-channel.test"));
    channel.setPassword(QStringLiteral("secret"));

    CountingTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisible(overlayHalifax());
    repo.setOccasionSource(QStringLiteral("live"));
    repo.setOccasionRows(seedPortRows());

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    vm.setSelectedOccasion(3);
    QCOMPARE(vm.detailName(), QStringLiteral("All aboard"));

    // The sheet was opened before any channel existed, so nothing has asked for
    // that row's art yet.
    const QString subject = ArtworkEnsure::occasionSubjectKey(
        overlayHalifax().date, QStringLiteral("15:00"),
        QStringLiteral("All aboard"));
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(QStringLiteral("http://artwork-channel.test"));
    QVERIFY(!sawSubjectKey(fake, subject));

    // paintDiary() keeps the selection (K22) and then ensures its art, so the
    // open sheet fills in rather than staying blank until the next tap.
    repo.emitChanged();
    QCOMPARE(vm.selectedOccasion(), 3);
    QTRY_VERIFY(sawSubjectKey(fake, subject));
}

void TstTodayViewModel::theViewModelOwnsNoDiaryChannelTimerOrRequest()
{
    const QString header = viewModelSource(QStringLiteral("features/today/TodayViewModel.h"));
    const QString body = viewModelSource(QStringLiteral("features/today/TodayViewModel.cpp"));
    QVERIFY(!header.isEmpty());
    QVERIFY(!body.isEmpty());

    // K24 / K13: the diary's request, its 60 s re-list and its prefetch walk all
    // belong to the repository. A ViewModel that grew any of them back could not
    // be tested without a network, and would re-acquire the poll per consumer.
    const QStringList forbidden{QStringLiteral("setOccasionChannel"),
                                QStringLiteral("ensureOccasions"),
                                QStringLiteral("setOccasionDay"),
                                QStringLiteral("ensureDay"),
                                QStringLiteral("kOccasionDescriptor"),
                                // PR 4: the re-list and the prefetch walk too.
                                QStringLiteral("refreshOccasions"),
                                QStringLiteral("prefetchOccasions"),
                                QStringLiteral("setOccasionRefreshMs")};
    for (const QString &token : forbidden) {
        QVERIFY2(!header.contains(token) && !body.contains(token),
                 qPrintable(QStringLiteral("TodayViewModel must not carry %1").arg(token)));
    }

    // The one timer this class may own is the artwork/caption poll of Brief 06b.
    QVERIFY2(header.count(QStringLiteral("QTimer m_")) == 1,
             "the diary refresh timer belongs to the repository (K24)");
}

// ---------------------------------------------------------------------------
// Brief 11 PR 4. The 60 s re-list and the prefetch walk are the repository's
// (K23, K24). What Today has to prove here is the other half of that split: a
// refresh it neither scheduled nor requested still reaches the model, through
// changed() and nothing else.
// ---------------------------------------------------------------------------

namespace {

const QString kDiaryOccasionsPath = QStringLiteral("/api/collections/occasions/records");

/// One-day live calendar, so the diary lists exactly one day and the prefetch
/// walk has nothing to add to the request count.
void scriptOneDayCalendarAndDiary(FakeArtworkTransport &fake, const QJsonArray &first,
                                  const QJsonArray &rest)
{
    scriptAuthOk(fake);
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip-escape"));
    trip.insert(QStringLiteral("ship"), QStringLiteral("Norwegian Escape"));
    trip.insert(QStringLiteral("reservation"), QStringLiteral("65851725"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    trip.insert(QStringLiteral("end"), QStringLiteral("2026-10-12"));
    QJsonArray trips;
    trips.append(trip);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, identityListBody(trips));

    QJsonArray days;
    days.append(identityDayJson(kDiaryDayId, QStringLiteral("2026-09-28"),
                                QStringLiteral("port"), QStringLiteral("Halifax"),
                                QStringLiteral("Canada")));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, identityListBody(days));
    TpSegmentScript::scriptNone(fake);

    ArtworkReply once;
    once.status = 200;
    once.body = identityListBody(first);
    fake.scriptOnce(QStringLiteral("GET"), kDiaryOccasionsPath, once);
    scriptReply(fake, QStringLiteral("GET"), kDiaryOccasionsPath, 200,
                identityListBody(rest));
}

/// Raw server rows for the diary list, in the arbitrary order a list may hold.
QJsonArray diaryItems(int count)
{
    const QStringList labels{QStringLiteral("Ashore / tender"),
                             QStringLiteral("Port time / excursion"),
                             QStringLiteral("Lunch ashore"),
                             QStringLiteral("Return to ship"),
                             QStringLiteral("Dinner onboard"),
                             QStringLiteral("Evening entertainment")};
    const QStringList starts{QStringLiteral("08:00"), QStringLiteral("09:00"),
                             QStringLiteral("12:00"), QStringLiteral("15:00"),
                             QStringLiteral("18:30"), QStringLiteral("20:30")};
    QJsonArray items;
    for (int i = 0; i < count && i < labels.size(); ++i) {
        QJsonObject row;
        row.insert(QStringLiteral("id"), QStringLiteral("o-%1").arg(i));
        row.insert(QStringLiteral("day"), kDiaryDayId);
        row.insert(QStringLiteral("label"), labels.at(i));
        row.insert(QStringLiteral("kind"), QStringLiteral("other"));
        row.insert(QStringLiteral("start"), starts.at(i));
        row.insert(QStringLiteral("dress_code"), QStringLiteral("casual"));
        items.append(row);
    }
    return items;
}

} // namespace

void TstTodayViewModel::aRepositoryRefreshChangesTheRowCountThroughTheChangedSignal()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    // Six rows now; the curator then cancels two, and only a re-list can know.
    scriptOneDayCalendarAndDiary(fake, diaryItems(6), diaryItems(4));

    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel diary(fake, kOccasionDescriptor);
    identity.setBaseUrl(kTestHost);
    identity.setPassword(QStringLiteral("secret"));
    identity.setCacheRoot(QDir(dir.path()).filePath(QStringLiteral("days")));
    identity.setLiveDateOverride(QDate(2026, 9, 28));
    diary.setBaseUrl(kTestHost);
    diary.setPassword(QStringLiteral("secret"));
    diary.setCacheRoot(QDir(dir.path()).filePath(QStringLiteral("occasions")));

    FixtureRepository fixture(&m_fixture);
    DayTripRepository repo(&fixture, &identity, &diary);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    QTRY_COMPARE(vm.occasions()->rowCount(), 6);
    QCOMPARE(roleAt(vm.occasions(), 0, "name").toString(),
             QStringLiteral("Ashore / tender"));

    // K24: the ViewModel scheduled nothing and asked for nothing. The row count
    // follows the repository's own re-list, through changed().
    repo.setOccasionRefreshMs(10);
    QTRY_COMPARE(vm.occasions()->rowCount(), 4);
    QCOMPARE(roleAt(vm.occasions(), 3, "name").toString(),
             QStringLiteral("Return to ship"));
    QVERIFY(vm.syncChip().isEmpty()); // a healthy refresh says nothing
}

void TstTodayViewModel::theViewModelStartsNoDiaryRequestWhenTheRepositoryRefreshes()
{
    CountingTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisible(overlayHalifax());
    repo.setState(SyncState::Ready);
    repo.setOccasionSource(QStringLiteral("live"));
    repo.setOccasionState(QStringLiteral("ready"));
    repo.setOccasionRows(seedPortRows());

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    AssetChannel channel(fake, kOccasionDescriptor);
    channel.setBaseUrl(kTestHost);
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    const int before = fake.calls().size();

    // A refresh the repository ran on its own: the ViewModel repaints and does
    // not reach for a channel it has no pointer to (K24).
    QVector<Occasion> fewer = seedPortRows();
    fewer.removeLast();
    repo.setOccasionRows(fewer);
    repo.emitChanged();
    QTest::qWait(30);

    QCOMPARE(vm.occasions()->rowCount(), 5);
    QCOMPARE(fake.calls().size(), before);
    QCOMPARE(repo.refreshCalls, 0);
    QCOMPARE(channel.occasionState(), QStringLiteral("idle"));
}

// ---------------------------------------------------------------------------
// Brief 12 PR 4 - seam 5. K7: the ashore sentence comes from the domain row on
// every non-fixture source, and from the authored string on the fixture arm.
// The repository has already applied the K5 source order (Brief 10 K5), so this
// getter branches on that one answer and does no I/O, no wait, and no parse.
// ---------------------------------------------------------------------------

namespace {

/// A port row with a call window on it, in minutes since ship midnight.
DayRow ashoreRow(std::optional<int> open, std::optional<int> close)
{
    DayRow row = liveRow(QDate(2026, 9, 28), QStringLiteral("port"),
                         QStringLiteral("Halifax"), QStringLiteral("Canada"), 3);
    row.gangwayOpenMin = open;
    row.allAboardMin = close;
    return row;
}

/// A display day still carrying the fixture's authored sentence. On a live
/// source this string must not reach the screen: DayTripRepository copies the
/// fixture snapshot wholesale, so it is there on every live day.
TripData dayWithAuthoredSentence()
{
    TripData day = parkedFixtureDay(QDate(2026, 9, 28),
                                    QStringLiteral("Halifax, Canada"));
    day.ashoreRange = QStringLiteral("ashore 8:00 – 4:30");
    return day;
}

const QString kHalifaxWindow = QStringLiteral("ashore 8:00 – 4:30");

} // namespace

void TstTodayViewModel::liveAshoreRangeIsFormattedFromTheVisibleRow()
{
    FakeTripRepository repo;
    repo.setSource(Source::Live); // wipes the snapshot and the day; call it first
    repo.setVisibleRow(ashoreRow(480, 990));
    repo.setState(SyncState::Ready);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);

    QCOMPARE(vm.ashoreRange(), kHalifaxWindow);
    QVERIFY(vm.hasAshoreRange());
}

void TstTodayViewModel::aStaleAshoreWindowNeverPaintsWithoutTheChip()
{
    // K6. A last-good window is still shown - a remembered call time beats no
    // call time - but never silently: the chip says the screen is not live.
    for (const SyncState state : {SyncState::Offline, SyncState::Failed}) {
        FakeTripRepository repo;
        repo.setSource(Source::LastGood);
        repo.setVisibleRow(ashoreRow(480, 990));
        repo.setState(state);

        TodayViewModel vm(nullptr);
        vm.setTripRepository(&repo);

        QCOMPARE(vm.ashoreRange(), kHalifaxWindow);
        QVERIFY(vm.hasAshoreRange());
        QVERIFY(!vm.syncChip().isEmpty());
    }
}

void TstTodayViewModel::anInFlightCheckStillPaintsTheLastGoodWindow()
{
    // K7's in-flight rule: a refresh in progress does not blank the window the
    // traveller is reading. Checking paints no chip, and that is correct - the
    // rows on screen are the last good ones and a request is under way.
    FakeTripRepository repo;
    repo.setSource(Source::LastGood);
    repo.setVisibleRow(ashoreRow(480, 990));
    repo.setState(SyncState::Checking);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);

    QCOMPARE(vm.ashoreRange(), kHalifaxWindow);
}

void TstTodayViewModel::theFixtureArmKeepsItsAuthoredSentence()
{
    // The fixture is a design document, not a data source: whatever the day row
    // happens to carry, the fixture arm paints the string the author wrote.
    for (const SyncState state : {SyncState::Idle, SyncState::Ready}) {
        FakeTripRepository repo;
        repo.setVisible(dayWithAuthoredSentence()); // source stays Fixture
        repo.setVisibleRow(ashoreRow(545, 1020));   // 9:05 - 5:00, ignored here
        repo.setState(state);

        TodayViewModel vm(nullptr);
        vm.setTripRepository(&repo);

        QCOMPARE(vm.ashoreRange(), kHalifaxWindow);
        QVERIFY(vm.hasAshoreRange());
    }
}

void TstTodayViewModel::aLiveSeaDayPaintsNoWindowAndNoFixtureLeak()
{
    // The defect this PR closes: a live sea day used to paint Halifax's ashore
    // sentence, because the repository copies the fixture snapshot wholesale.
    // The display struct still carries it here; the screen must not.
    FakeTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisible(dayWithAuthoredSentence());
    repo.setVisibleRow(ashoreRow(std::nullopt, std::nullopt));
    repo.setState(SyncState::Ready);

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);

    QVERIFY(!repo.snapshot().visible.ashoreRange.isEmpty());
    QVERIFY(vm.ashoreRange().isEmpty());
    QVERIFY(!vm.hasAshoreRange());
}

void TstTodayViewModel::aLiveHalfWindowPaintsNothing()
{
    // K5 through the ViewModel: one bound is no window, from either side.
    FakeTripRepository openOnly;
    openOnly.setSource(Source::Live);
    openOnly.setVisible(dayWithAuthoredSentence());
    openOnly.setVisibleRow(ashoreRow(480, std::nullopt));

    TodayViewModel first(nullptr);
    first.setTripRepository(&openOnly);
    QVERIFY(first.ashoreRange().isEmpty());
    QVERIFY(!first.hasAshoreRange());

    FakeTripRepository closeOnly;
    closeOnly.setSource(Source::Live);
    closeOnly.setVisible(dayWithAuthoredSentence());
    closeOnly.setVisibleRow(ashoreRow(std::nullopt, 990));

    TodayViewModel second(nullptr);
    second.setTripRepository(&closeOnly);
    QVERIFY(second.ashoreRange().isEmpty());
    QVERIFY(!second.hasAshoreRange());
}

void TstTodayViewModel::aLiveDayWithNoRowPaintsNoWindow()
{
    // A live source that has not resolved a visible day yet. There is nothing
    // to format, and the fixture string is not a fallback.
    FakeTripRepository repo;
    repo.setSource(Source::Live);
    QVERIFY(!repo.visibleDay());

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    QVERIFY(vm.ashoreRange().isEmpty());
    QVERIFY(!vm.hasAshoreRange());
}

void TstTodayViewModel::aSeaDayHideDoesNotClearAnotherDaysWindow()
{
    // K6. The hide belongs to the day, not to the screen: paging back onto the
    // port day paints its window again, with no refresh and no re-parse.
    FakeTripRepository repo;
    repo.setSource(Source::Live);
    repo.setVisibleRow(ashoreRow(480, 990));

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);
    QCOMPARE(vm.ashoreRange(), kHalifaxWindow);

    repo.setVisibleRow(ashoreRow(std::nullopt, std::nullopt));
    repo.emitChanged();
    QVERIFY(vm.ashoreRange().isEmpty());

    repo.setVisibleRow(ashoreRow(480, 990));
    repo.emitChanged();
    QCOMPARE(vm.ashoreRange(), kHalifaxWindow);
}

void TstTodayViewModel::theSessionRunsAFifthChannelOnTheOneTransport()
{
    // Brief 14 K15. A fifth descriptor is a row in the session's own table, not
    // a fifth Network stack: one transport, one login, one cache-root block.
    qunsetenv("TP_URL");
    ArtworkSession session;
    session.configureFromEnvironment();

    AssetChannel *group = session.channel(kCheckinDescriptor);
    QVERIFY(group);
    QCOMPARE(QString(group->descriptor().name), QStringLiteral("checkins"));
    QCOMPARE(&group->transport(), &session.channel()->transport());
    for (const AssetDescriptor *other :
         {&kArtworkDescriptor, &kCaptionDescriptor, &kDayIdentityDescriptor,
          &kOccasionDescriptor}) {
        QVERIFY(session.channel(*other) != group);
    }
    // TP_URL is unset for every ctest process, so the fifth channel is idle in
    // exactly the way the other four are: it opens nothing and asks nothing.
    QCOMPARE(group->groupActorState(), QStringLiteral("unknown"));
    QVERIFY(!group->groupFeed().listedKnown);
}

void TstTodayViewModel::todayReadsFakeRepository()
{
    FakeTripRepository fake;
    fake.setVisible(m_fixture.data());
    fake.setDays(m_fixture.days());
    fake.setArtwork(m_fixture.manifest());
    fake.setCaptions(m_fixture.captionsManifest());

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, September 28"));
    QCOMPARE(vm.journalLine(), QStringLiteral("Escape · day 3 of 17"));
    QCOMPARE(vm.stampPlace(), QStringLiteral("HALIFAX"));
    QCOMPARE(vm.occasions()->rowCount(), 4);
    QVERIFY(vm.isLiveDay());
    QVERIFY(vm.canGoPrev());
    QVERIFY(vm.canGoNext());
}

void TstTodayViewModel::todayPagesThroughFakeRepository()
{
    FakeTripRepository fake;
    fake.setVisible(m_fixture.data());
    fake.setDays(m_fixture.days());

    TodayViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    vm.selectNextDay();
    QCOMPARE(vm.dateLabel(), QStringLiteral("Tuesday, September 29"));
    QVERIFY(!vm.isLiveDay());
    vm.selectLiveDay();
    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, September 28"));
}

void TstTodayViewModel::todayNotifiesWhenFakeEmitsChanged()
{
    FakeTripRepository fake;
    fake.setVisible(m_fixture.data());
    TodayViewModel vm(nullptr);
    vm.setTripRepository(&fake);
    QSignalSpy journal(&vm, &TodayViewModel::journalChanged);
    TripData next = m_fixture.data();
    next.shipShortName = QStringLiteral("Prima");
    next.dayNumber = 2;
    next.dayCount = 10;
    fake.setVisible(next);
    fake.emitChanged();
    QCOMPARE(journal.count(), 1);
    QCOMPARE(vm.journalLine(), QStringLiteral("Prima · day 2 of 10"));

    next.shipShortName.clear();
    fake.setVisible(next);
    fake.emitChanged();
    QCOMPARE(journal.count(), 2);
    QCOMPARE(vm.journalLine(), QStringLiteral("Day 2 of 10"));
}

void TstTodayViewModel::todayCreateWiresFixtureRepository()
{
    QQmlEngine engine;
    TodayViewModel *today = TodayViewModel::create(&engine, nullptr);
    QVERIFY(today);
    QCOMPARE(today->dateLabel(), QStringLiteral("Monday, September 28"));
    delete today;
}

void TstTodayViewModel::notifyAllPlantsFixtureTripWindowOnScanSession()
{
    FixtureRepository repo(&m_fixture);
    QCOMPARE(repo.days().size(), 17);
    for (const DayRow &row : repo.days())
        QVERIFY(row.date != QDate(2026, 10, 13));

    const TripWindow expected = tripWindowFrom(repo.days());
    QCOMPARE(expected.days.size(), 18);
    QCOMPARE(expected.days.last().date, QDate(2026, 10, 13));

    ScanSession::instance()->setTripWindow(TripWindow{});
    TodayViewModel vm(nullptr);
    vm.setTripRepository(&repo);

    const TripWindow planted = ScanSession::instance()->tripWindow();
    QCOMPARE(planted.start, expected.start);
    QCOMPARE(planted.end, expected.end);
    QCOMPARE(planted.days.size(), expected.days.size());
    for (int i = 0; i < expected.days.size(); ++i) {
        QCOMPARE(planted.days.at(i).date, expected.days.at(i).date);
        QCOMPARE(planted.days.at(i).id, expected.days.at(i).id);
        QCOMPARE(planted.days.at(i).shipOffsetMin, expected.days.at(i).shipOffsetMin);
    }

    QCOMPARE(repo.days().size(), 17);
    while (vm.canGoPrev())
        vm.selectPrevDay();
    int pages = 0;
    while (true) {
        QVERIFY(!vm.dateLabel().contains(QStringLiteral("October 13")));
        ++pages;
        if (!vm.canGoNext())
            break;
        vm.selectNextDay();
    }
    QCOMPARE(pages, 17);
    QCOMPARE(repo.days().size(), 17);
}

void TstTodayViewModel::todayStillPaintsTheFixtureInThisPr()
{
    QFile source(QDir(QStringLiteral(TP_REPO_ROOT))
                     .filePath(QStringLiteral("features/today/TodayViewModel.cpp")));
    QVERIFY(source.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString text = QString::fromUtf8(source.readAll());
    source.close();
    QVERIFY(!text.contains(QStringLiteral("DayTripRepository")));
}

void TstTodayViewModel::dayEventsAndEmptyCalendarGuards()
{
    TodayViewModel vm(nullptr);
    QCOMPARE(vm.currentDateIso(), QString());
    vm.setTripRepository(nullptr);
    QCOMPARE(vm.addEvent(QStringLiteral("09:00"), QStringLiteral("Walk"), QString()), QString());

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    DayEventStore first;
    first.setStoragePath(dir.filePath(QStringLiteral("events-a.json")));
    DayEventStore second;
    second.setStoragePath(dir.filePath(QStringLiteral("events-b.json")));
    vm.setDayEventStore(&first);
    vm.setDayEventStore(&first);
    vm.setDayEventStore(&second);
    QCOMPARE(vm.addEvent(QStringLiteral("09:00"), QStringLiteral("Walk"), QString()), QString());

    vm.setTripRepository(wrap(&m_fixture));
    QCOMPARE(vm.addEvent(QStringLiteral("09:00"), QStringLiteral("   "), QString()), QString());
    vm.removeEvent(QStringLiteral("missing-event"));
    vm.setDayEventStore(nullptr);
    vm.removeEvent(QStringLiteral("missing-event"));
}

QTEST_MAIN(TstTodayViewModel)
#include "tst_today_view_model.moc"
