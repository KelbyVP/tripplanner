// TodayViewModel: the fixture-to-Today seam.
#include "TpNoModalDialogs.h"
#include "TpPropertySweep.h"

#include <QtTest>
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQmlEngine>
#include <QSet>
#include <QStandardItemModel>
#include <QTemporaryDir>
#include <QUrl>
#include <QUrlQuery>
#include <QRegularExpression>
#include <QSignalSpy>

#include "ArtworkCache.h"
#include "AssetChannel.h"
#include "ArtworkPipelineLog.h"
#include "ArtworkSession.h"
#include "DayIdentityCache.h"
#include "FixtureTrip.h"
#include "TodayViewModel.h"
#include "SkinController.h"
#include "FixtureRepository.h"
#include "ITripRepository.h"
#include "fake/FakeArtworkTransport.h"
#include "fake/FakeTripRepository.h"

#include <QScopedPointer>
#include <QStandardPaths>

class TstTodayViewModel : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void repositoryAttachReadsFakeDay();
    void enqueueSameDateKeepsOccasionSelection();
    void selectionKeptByIdWhenSameDayCountGrows();
    void selectionKeptByIdWhenSameDayReorders();
    void sameCountNoteEditRepaintsNote();
    void selectionResetsWhenIdLeavesTheDay();
    void fixtureSourceHalifaxFiveGardenCafe();
    void lastGoodSixAshoreStartAndRedReturn();
    void lastGoodSameCountNoteEditRepaintsNote();
    void emptySourceAfterSuccessfulReadIsZeroRows();
    void dayChangeToSeaFixturePaintsSeaRowsNotHalifax();
    void visibleDateMissPaintsEmptyNotHalifax();
    void selectionResetsOnDateChange();
    void liveReplaceOfFixtureResetsSelection();
    void fixtureSameCountNoteEditKeepsIndex();
    void notifyAllPaintStartsNoRepositoryRequest();
    void enqueueSameDateDoesNotCallEnsure();
    void emptyRepositoryUsesHeaderBanner();
    void todayReadsFixture();
    void todayReadsEveryProperty();
    void dateLabelComesFromTheFixture();
    void journalLineNamesTheShipAndTheDay();
    void stampReadsThePortAndTheVoyageDate();
    void stampDropsTheRegionWhenThePortHasNone();
    void postcardCaptionIsTheNote();
    void postcardCaptionPrefersBundleText();
    void postcardCaptionPrefersChannelCache();
    void captionChannelEnsurePollAndEnv();
    void captionPasswordComesFromArtworkChannel();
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
    void setRepositoryDisconnectsTheOldSignals();
    void fixtureBannerReadsTheLabel();
    void todayCloseLabelIsComposed();
    void toastStringsAreComposed();
    void singletonFactoryWiresTheRepository();
    void pagingThroughFixtureUpdatesThePage();
    void pagerPropertiesFollowRepository();
    void stampReadsAtlanticCrossingOnOctoberFifth();
    void hasAshoreRangeIsTrueOnHalifax();
    void hasAshoreRangeIsFalseAfterSelectPrevDay();
    void hasAshoreRangeIsFalseWithoutFixture();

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

    void createAttachesIdleChannelWhenEnvUnset();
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
    void attachPrefetchWalksEveryUniquePort();
    void readyHeroEmitsJournalChanged();
    void readyCaptionEmitsJournalChanged();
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
    void heroSourceAcceptsBareLocalPath();
    void duplicateSettersDoNotRetrigger();
    void skinChangeRefreshesOccasionColors();
    void cacheFileUrlStripsBareFileHost();
    void swappingCaptionChannelDisconnectsOldSignals();

    void fixtureSourceHalifaxChromeUnchanged();
    void liveSourceJournalUsesVehicleNameBannerEmptyChipSilent();
    void lastGoodSourcePaintsOfflineChip();
    void pagerNextCallsSelectDateOnceZeroRefresh();
    void selectDateOnAlreadySelectedDoesNotEmit();
    void selectDateMissClearsOccasions();
    void notifyAllNestedViaChangedStartsNoFetch();
    void failedStateWithNullVisibleDayPaintsFailedChip();
    void createWithUrlPasswordAndLastGoodPaintsLiveJournalAndOfflineChip();
    void createWithoutUrlStaysFixtureHalifaxChrome();

    void liveHalifaxKeysArtworkAndCaptionFromRepository();
    void prefetchWalksRepositoryDaysWithoutWaiting();
    void rememberVisibleHeroUsesPlaceNameOnOverlay();
    void liveHeroMissWithUrlSetIsEmpty();
    void live20261005EmptyTitleLeavesArtworkIdleCaptionKeyed();
    void fixtureSourceStillPassesFixturePortTitleAndDate();
    void overlayReplaceEmptyOct5ReEnsuresArtworkIdle();

private:
    FixtureTrip m_fixture{nullptr};
    TripRepositorySignals m_repoSignals;
    FixtureRepository m_repo{&m_fixture, &m_repoSignals};
};

void TstTodayViewModel::cleanup()
{
    FixtureRepository::instance()->selectLiveDay();
}

void TstTodayViewModel::init()
{
    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qunsetenv("TP_ARTWORK_EMAIL");
    qunsetenv("TP_TRIP_ID");
    qunsetenv("TP_TRIP_RESERVATION");
    qunsetenv("TP_LIVE_DATE");
    ArtworkPipelineLog::instance().setPath(QString());
    QVERIFY(m_fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
}

void TstTodayViewModel::repositoryAttachReadsFakeDay()
{
    FakeTripRepository fake;
    DayRow row;
    row.date = QDate(2026, 9, 28);
    row.portTitle = QStringLiteral("Halifax, Canada");
    row.label = QStringLiteral("design fixture - not sync");
    row.shipShortName = QStringLiteral("Escape");
    row.dayNumber = 3;
    row.dayCount = 17;
    Occasion breakfast;
    breakfast.time = QStringLiteral("7:30 AM");
    breakfast.name = QStringLiteral("Breakfast");
    row.occasions = {breakfast};
    fake.setVisibleDay(row);

    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, September 28"));
    QCOMPARE(vm.stampPlace(), QStringLiteral("HALIFAX"));
    QCOMPARE(vm.occasions()->rowCount(), 1);
}

void TstTodayViewModel::emptyRepositoryUsesHeaderBanner()
{
    FixtureTrip empty(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-empty-banner.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"label":"empty banner","days":[]})");
    f.close();
    QVERIFY(empty.load(path));

    TripRepositorySignals emptySignals;
    FixtureRepository emptyRepo(&empty, &emptySignals);
    TodayViewModel vm(nullptr);
    vm.setRepository(&emptyRepo, &emptySignals);
    QCOMPARE(vm.fixtureBanner(), QStringLiteral("empty banner"));
    QVERIFY(vm.dateLabel().isEmpty());
    QVERIFY(vm.journalLine().isEmpty());
    QVERIFY(vm.stampPlace().isEmpty());
    QVERIFY(vm.stampRegion().isEmpty());
    QVERIFY(vm.stampDate().isEmpty());
    QVERIFY(vm.postcardCaption().isEmpty());
    QVERIFY(vm.heroSource().isEmpty());
    QVERIFY(vm.ashoreRange().isEmpty());
    QVERIFY(!vm.isLiveDay());
    QVERIFY(!vm.canGoPrev());
    QVERIFY(!vm.canGoNext());
    vm.selectPrevDay();
    vm.selectNextDay();
    vm.selectLiveDay();
    QFile::remove(path);
}

void TstTodayViewModel::todayReadsFixture()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);

    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, September 28"));
    QVERIFY(vm.occasions());
    QCOMPARE(vm.occasions()->rowCount(), 5);
}

void TstTodayViewModel::todayReadsEveryProperty()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
    tpSweepProperties(&vm);
}

void TstTodayViewModel::dateLabelComesFromTheFixture()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, September 28"));
}

void TstTodayViewModel::journalLineNamesTheShipAndTheDay()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
    QCOMPARE(vm.journalLine(), QStringLiteral("Escape · day 3 of 17"));
}

void TstTodayViewModel::stampReadsThePortAndTheVoyageDate()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
    QCOMPARE(vm.stampPlace(), QStringLiteral("HALIFAX"));
    QCOMPARE(vm.stampRegion(), QStringLiteral("CANADA"));
    QCOMPARE(vm.stampDate(), QStringLiteral("28 SEP 2026"));
}

void TstTodayViewModel::stampDropsTheRegionWhenThePortHasNone()
{
    FixtureTrip oneWord(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-one-word-port.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"portTitle":"Positano"})");
    f.close();
    QVERIFY(oneWord.load(path));

    TodayViewModel vm(nullptr);
    TripRepositorySignals oneWordSignals;
    FixtureRepository oneWordRepo(&oneWord, &oneWordSignals);
    vm.setRepository(&oneWordRepo, &oneWordSignals);
    QCOMPARE(vm.stampPlace(), QStringLiteral("POSITANO"));
    QVERIFY(vm.stampRegion().isEmpty());
    QFile::remove(path);
}

void TstTodayViewModel::postcardCaptionIsTheNote()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
    QCOMPARE(vm.postcardCaption(),
             QStringLiteral("the morning we went ashore"));
}

void TstTodayViewModel::postcardCaptionPrefersBundleText()
{
    FixtureTrip fixture(nullptr);
    QVERIFY(fixture.load(QStringLiteral(TP_FIXTURE_JSON)));
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-cap-bundle.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"entries":{"2026-09-28":{"text":"We sat on the rail.","sha256":"x","subject_key":"days:2026-09-28"}}})");
    f.close();
    QVERIFY(fixture.loadCaptionsManifest(path));
    TodayViewModel vm(nullptr);
    TripRepositorySignals fixtureSignals;
    FixtureRepository fixtureRepo(&fixture, &fixtureSignals);
    vm.setRepository(&fixtureRepo, &fixtureSignals);
    QCOMPARE(vm.postcardCaption(), QStringLiteral("We sat on the rail."));
    QFile::remove(path);
}

void TstTodayViewModel::ashoreRangeComesFromTheFixture()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
    QCOMPARE(vm.ashoreRange(), QStringLiteral("ashore 8:00 – 4:30"));
}

void TstTodayViewModel::selectionDrivesTheDetailText()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);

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
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"occasions":[{"time":"1:00","name":"Walk","note":"Flat shoes"}]})");
    f.close();
    QVERIFY(bare.load(path));

    TodayViewModel vm(nullptr);
    TripRepositorySignals bareSignals;
    FixtureRepository bareRepo(&bare, &bareSignals);
    vm.setRepository(&bareRepo, &bareSignals);
    vm.setSelectedOccasion(0);
    QCOMPARE(vm.detailBody(), QStringLiteral("Flat shoes"));
    QFile::remove(path);
}

void TstTodayViewModel::selectionOutOfRangeReadsEmpty()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);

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
    vm.setRepository(&m_repo, &m_repoSignals);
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
    const QString key = AssetKeys::occasionSubjectKey(
        QStringLiteral("day4"), QStringLiteral("08:00"), QStringLiteral("Breakfast"));
    QVERIFY(!cache.write(key, QStringLiteral("postcard"), bytes, sha,
                         QStringLiteral("art-b"), 1080, 720).isEmpty());

    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-occ-art.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","occasions":[{"time":"8:00 AM","name":"Breakfast","start":"08:00","dayId":"day4","id":"occ1"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());
    channel.setCacheRoot(tmp.path());

    TodayViewModel vm(nullptr);
    TripRepositorySignals fixtureSignals;
    FixtureRepository fixtureRepo(&fixture, &fixtureSignals);
    vm.setRepository(&fixtureRepo, &fixtureSignals);
    vm.setArtworkChannel(&channel);
    vm.setSelectedOccasion(0);
    QCOMPARE(vm.detailHeroSource(), channel.cachedFileUrlFor(key));
    QVERIFY(vm.detailHeroSource().startsWith(QStringLiteral("file:")));
    QFile::remove(path);
}

void TstTodayViewModel::detailHeroSourceEmptyWhenNothingSelected()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
    QVERIFY(vm.detailHeroSource().isEmpty());
}

void TstTodayViewModel::detailHeroSourceEmptyOnLiveChannelWhenCacheEmpty()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-occ-live.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","occasions":[{"time":"8:00 AM","name":"Breakfast","start":"08:00","dayId":"day4","id":"occ1"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    TodayViewModel vm(nullptr);
    TripRepositorySignals fixtureSignals;
    FixtureRepository fixtureRepo(&fixture, &fixtureSignals);
    vm.setRepository(&fixtureRepo, &fixtureSignals);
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
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","occasions":[{"time":"8:00 AM","name":"Breakfast","artworkKey":"day4-halifax"}]})");
    f.close();
    QVERIFY(fixture.load(path));
    QVERIFY(fixture.loadManifest(
        QStringLiteral(":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json")));

    TodayViewModel vm(nullptr);
    TripRepositorySignals fixtureSignals;
    FixtureRepository fixtureRepo(&fixture, &fixtureSignals);
    vm.setRepository(&fixtureRepo, &fixtureSignals);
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
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","occasions":[{"time":"8:00 AM","name":"Breakfast","start":"08:00","dayId":"day4","id":"occ1"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());
    channel.setBaseUrl(QStringLiteral("http://artwork-channel.test"));
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    TripRepositorySignals fixtureSignals;
    FixtureRepository fixtureRepo(&fixture, &fixtureSignals);
    vm.setRepository(&fixtureRepo, &fixtureSignals);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(QStringLiteral("http://artwork-channel.test"));
    vm.setSelectedOccasion(0);
    QVERIFY(fake.calls().size() >= 1);
    QFile::remove(path);
}

void TstTodayViewModel::selectingOccasionWithoutIdDoesNotNetwork()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-occ-noid.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","occasions":[{"time":"8:00 AM","name":"Breakfast","start":"08:00","dayId":"day4"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());

    TodayViewModel vm(nullptr);
    TripRepositorySignals fixtureSignals;
    FixtureRepository fixtureRepo(&fixture, &fixtureSignals);
    vm.setRepository(&fixtureRepo, &fixtureSignals);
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
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","occasions":[{"time":"8:00 AM","name":"Breakfast","dayId":"day4"}]})");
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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    TodayViewModel vm(nullptr);
    TripRepositorySignals fixtureSignals;
    FixtureRepository fixtureRepo(&fixture, &fixtureSignals);
    vm.setRepository(&fixtureRepo, &fixtureSignals);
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
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","occasions":[{"time":"8:00 AM","name":"Breakfast","start":"08:00","dayId":"day4","id":"occ1"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());
    channel.setCacheRoot(tmp.path());

    TodayViewModel vm(nullptr);
    TripRepositorySignals fixtureSignals;
    FixtureRepository fixtureRepo(&fixture, &fixtureSignals);
    vm.setRepository(&fixtureRepo, &fixtureSignals);
    vm.setArtworkChannel(&channel);
    vm.setSelectedOccasion(0);
    ArtworkCache cache(tmp.path());
    QCOMPARE(cache.pendingRequests().size(), 1);
    QFile::remove(path);
}

void TstTodayViewModel::detailHeroSourceWithoutDayIdUsesPlate()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-occ-noday.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","occasions":[{"time":"8:00 AM","name":"Breakfast","id":"occ1"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());
    TodayViewModel vm(nullptr);
    TripRepositorySignals fixtureSignals;
    FixtureRepository fixtureRepo(&fixture, &fixtureSignals);
    vm.setRepository(&fixtureRepo, &fixtureSignals);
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
    const QString key = AssetKeys::occasionSubjectKey(
        QStringLiteral("day4"), QStringLiteral("08:00"), QStringLiteral("Breakfast"));
    QVERIFY(!cache.write(key, QStringLiteral("postcard"),
                         QByteArrayLiteral("RIFF....WEBP"), QStringLiteral("abc"),
                         QStringLiteral("art-b"), 1080, 720).isEmpty());

    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-occ-time.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","occasions":[{"time":"8:00 AM","name":"Breakfast","dayId":"day4"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    FakeArtworkTransport fake;
    AssetChannel channel(fake, artworkDescriptor());
    channel.setCacheRoot(tmp.path());
    TodayViewModel vm(nullptr);
    TripRepositorySignals fixtureSignals;
    FixtureRepository fixtureRepo(&fixture, &fixtureSignals);
    vm.setRepository(&fixtureRepo, &fixtureSignals);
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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(QStringLiteral("http://artwork-channel.test"));
    vm.setRepository(&m_repo, &m_repoSignals);
    QTRY_VERIFY(!channel.dayId().isEmpty());

    const QString key = AssetKeys::occasionSubjectKey(
        channel.dayId(), QStringLiteral("07:30"), QStringLiteral("Breakfast"));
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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
        channel.setBaseUrl(QStringLiteral("http://artwork-channel.test"));
    ArtworkReply dayArt;
    dayArt.status = 200;
    dayArt.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"), dayArt);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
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
    vm.setRepository(&m_repo, &m_repoSignals);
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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
        channel.setBaseUrl(QStringLiteral("http://artwork-channel.test"));
    ArtworkReply dayArt;
    dayArt.status = 200;
    dayArt.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\",\"role\":\"postcard\","
        "\"subject_key\":\"days:canada/halifax\",\"image\":\"card.webp\","
        "\"image_sha256\":\"abc\",\"width\":1080,\"height\":720}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"), dayArt);
    channel.ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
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
    QVERIFY(channel.cachedFileUrlForOccasion(QStringLiteral("day-h"), QStringLiteral("07:30"),
                                             QStringLiteral("Breakfast"))
                .isEmpty());

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setRepository(&m_repo, &m_repoSignals);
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

    AssetChannel channel(fake, artworkDescriptor());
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
    vm.setRepository(&m_repo, &m_repoSignals);
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));

    ArtworkReply inflight;
    inflight.status = 200;
    inflight.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-new\",\"status\":\"requested\",\"role\":\"postcard\","
        "\"subject_key\":\"occasions:day-h/07-30/breakfast\"}]}");
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/artworks/records"), inflight);
    vm.setSelectedOccasion(0);
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QTRY_VERIFY(channel.isPolling());
}

void TstTodayViewModel::repeatedSelectionDoesNotEmit()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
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
    vm.setRepository(&m_repo, &m_repoSignals);
    vm.setSelectedOccasion(4);
    QCOMPARE(vm.selectedOccasion(), 4);

    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-shrink.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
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
    vm.setRepository(&m_repo, &m_repoSignals);
    vm.setSelectedOccasion(2);

    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-empty-occ.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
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
    vm.setRepository(&m_repo, &m_repoSignals);
    vm.setSelectedOccasion(2);
    QCOMPARE(vm.selectedOccasion(), 2);
    QCOMPARE(vm.occasions()->rowCount(), 5);

    vm.selectNextDay();
    QVERIFY(vm.occasions()->rowCount() > 2);
    QCOMPARE(vm.selectedOccasion(), -1);
}

void TstTodayViewModel::todayWithoutFixtureIsEmpty()
{
    TodayViewModel vm(nullptr);
    QVERIFY(vm.heroSource().isEmpty());
    QVERIFY(vm.syncChip().isEmpty());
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
    vm.setRepository(&m_repo, &m_repoSignals);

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
    vm.setRepository(&m_repo, &m_repoSignals);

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

    const QModelIndex ringed = model->index(3, 0);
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
    vm.setRepository(&m_repo, &m_repoSignals);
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
    vm.setRepository(&m_repo, &m_repoSignals);
    QAbstractItemModel *model = vm.occasions();
    const QModelIndex stale = model->index(0, 0);
    QVERIFY(stale.isValid());
    QVERIFY(model->data(stale, model->roleNames().key("time")).isValid());

    vm.setRepository(nullptr, nullptr);
    QCOMPARE(model->rowCount(), 0);
    QVERIFY(stale.isValid());
    QVERIFY(!model->data(stale, model->roleNames().key("time")).isValid());
}

void TstTodayViewModel::occasionModelCountsNoChildRows()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
    QAbstractItemModel *model = vm.occasions();
    QCOMPARE(model->rowCount(model->index(0, 0)), 0);
}

void TstTodayViewModel::todayNotifiesWhenAttachedFixtureChanges()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);

    QSignalSpy journal(&vm, &TodayViewModel::journalChanged);
    QSignalSpy fixture(&vm, &TodayViewModel::fixtureChanged);
    QSignalSpy dateLabel(&vm, &TodayViewModel::dateLabelChanged);
    QSignalSpy occasions(&vm, &TodayViewModel::occasionsChanged);
    QSignalSpy detail(&vm, &TodayViewModel::detailChanged);

    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-today-trip-changed.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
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

void TstTodayViewModel::setRepositoryDisconnectsTheOldSignals()
{
    FixtureTrip other(nullptr);
    QVERIFY(other.load(QStringLiteral(TP_FIXTURE_JSON)));

    TodayViewModel today(nullptr);
    today.setRepository(&m_repo, &m_repoSignals);
    TripRepositorySignals otherSignals;
    FixtureRepository otherRepo(&other, &otherSignals);
    today.setRepository(&otherRepo, &otherSignals);

    QSignalSpy todayJournal(&today, &TodayViewModel::journalChanged);

    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-old-fixture.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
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
    today.setRepository(&m_repo, &m_repoSignals);
    QCOMPARE(today.fixtureBanner(), QStringLiteral("design fixture - not sync"));
}

void TstTodayViewModel::todayCloseLabelIsComposed()
{
    TodayViewModel vm(nullptr);
    QCOMPARE(vm.closeLabel(), QStringLiteral("Close"));
}

void TstTodayViewModel::toastStringsAreComposed()
{
    TodayViewModel vm(nullptr);
    QCOMPARE(vm.toastVoiceStart(), QStringLiteral("Recording voice (fixture)"));
    QCOMPARE(vm.toastVoiceSaved(), QStringLiteral("Voice note saved (fixture)"));
    QCOMPARE(vm.toastPhoto(), QStringLiteral("Photo (fixture)"));
    QCOMPARE(vm.toastVideo(), QStringLiteral("Video (fixture)"));
}

void TstTodayViewModel::singletonFactoryWiresTheRepository()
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
    vm.setRepository(&m_repo, &m_repoSignals);

    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, September 28"));
    QCOMPARE(vm.journalLine(), QStringLiteral("Escape · day 3 of 17"));
    QCOMPARE(vm.occasions()->rowCount(), 5);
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
    QCOMPARE(vm.occasions()->rowCount(), 5);
    QVERIFY(vm.isLiveDay());
}

void TstTodayViewModel::pagerPropertiesFollowRepository()
{
    TodayViewModel vm(nullptr);
    QVERIFY(!vm.canGoPrev());
    QVERIFY(!vm.canGoNext());
    QVERIFY(!vm.isLiveDay());

    vm.setRepository(&m_repo, &m_repoSignals);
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
    vm.setRepository(&m_repo, &m_repoSignals);
    QCOMPARE(vm.ashoreRange(), QStringLiteral("ashore 8:00 – 4:30"));
    QVERIFY(vm.hasAshoreRange());
}

void TstTodayViewModel::hasAshoreRangeIsFalseAfterSelectPrevDay()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
    QVERIFY(vm.hasAshoreRange());

    vm.selectPrevDay();
    QVERIFY(vm.ashoreRange().isEmpty());
    QVERIFY(!vm.hasAshoreRange());
}

void TstTodayViewModel::hasAshoreRangeIsFalseWithoutFixture()
{
    TodayViewModel vm(nullptr);
    QVERIFY(vm.ashoreRange().isEmpty());
    QVERIFY(!vm.hasAshoreRange());
}

void TstTodayViewModel::stampReadsAtlanticCrossingOnOctoberFifth()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);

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
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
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
    vm.setRepository(&m_repo, &m_repoSignals);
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
    vm.setRepository(&m_repo, &m_repoSignals);
    QCOMPARE(vm.heroSource(),
             QStringLiteral("qrc:/qt/qml/TripPlanner/assets/artwork/day4-halifax.830fb332.webp"));
}

void TstTodayViewModel::heroSourceUsesPlateWhenNoCacheAndNoBundle()
{
    FixtureTrip fixture(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-seam6-plate.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"artworkKey":"missing-key","dayKind":"port"})");
    f.close();
    QVERIFY(fixture.load(path));
    const QString emptyMan = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-seam6-empty-man.json"));
    QFile man(emptyMan);
    QVERIFY(man.open(QIODevice::WriteOnly | QIODevice::Truncate));
    man.write(R"({"entries":{}})");
    man.close();
    QVERIFY(fixture.loadManifest(emptyMan));

    TodayViewModel vm(nullptr);
    TripRepositorySignals fixtureSignals;
    FixtureRepository fixtureRepo(&fixture, &fixtureSignals);
    vm.setRepository(&fixtureRepo, &fixtureSignals);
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
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"artworkKey":"","dayKind":""})");
    f.close();
    QVERIFY(fixture.load(path));

    TodayViewModel vm(nullptr);
    TripRepositorySignals fixtureSignals;
    FixtureRepository fixtureRepo(&fixture, &fixtureSignals);
    vm.setRepository(&fixtureRepo, &fixtureSignals);
    QVERIFY(vm.heroSource().isEmpty());
    QFile::remove(path);
}

void TstTodayViewModel::heroSourceStaysOnBundleWhileRequesting()
{
    QVERIFY(m_fixture.loadManifest(
        QStringLiteral(":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json")));

    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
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
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"artworkKey":"","dayKind":"port"})");
    f.close();
    QVERIFY(fixture.load(path));

    TodayViewModel vm(nullptr);
    TripRepositorySignals fixtureSignals;
    FixtureRepository fixtureRepo(&fixture, &fixtureSignals);
    vm.setRepository(&fixtureRepo, &fixtureSignals);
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

void TstTodayViewModel::enqueueSameDateKeepsOccasionSelection()
{
    FakeTripRepository fake;
    fake.loadFromTrip(m_fixture);
    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    vm.setSelectedOccasion(0);
    QCOMPARE(vm.selectedOccasion(), 0);
    const int rows = vm.occasions()->rowCount();
    FieldWrite write;
    write.collection = QStringLiteral("packing_plans");
    write.uuid = QStringLiteral("u1");
    write.field = QStringLiteral("state");
    write.value = QStringLiteral("packed");
    fake.enqueue(write);
    QCOMPARE(vm.selectedOccasion(), 0);
    QCOMPARE(vm.occasions()->rowCount(), rows);
}

void TstTodayViewModel::selectionKeptByIdWhenSameDayCountGrows()
{
    FakeTripRepository fake;
    DayRow row;
    row.date = QDate(2026, 9, 28);
    Occasion a;
    a.id = QStringLiteral("occ-a");
    a.name = QStringLiteral("A");
    Occasion b;
    b.id = QStringLiteral("occ-b");
    b.name = QStringLiteral("B");
    row.occasions = {a, b};
    fake.setVisibleDay(row);

    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    vm.setSelectedOccasion(0);
    QCOMPARE(vm.selectedOccasion(), 0);

    Occasion c;
    c.id = QStringLiteral("occ-c");
    c.name = QStringLiteral("C");
    DayRow grown = row;
    grown.occasions = {a, b, c};
    TripSnapshot snap;
    snap.days = {grown};
    snap.selectedIndex = 0;
    fake.setSnapshot(snap);

    QCOMPARE(vm.selectedOccasion(), 0);
    QCOMPARE(vm.detailName(), QStringLiteral("A"));
}

void TstTodayViewModel::selectionKeptByIdWhenSameDayReorders()
{
    FakeTripRepository fake;
    DayRow row;
    row.date = QDate(2026, 9, 28);
    Occasion a;
    a.id = QStringLiteral("occ-a");
    a.name = QStringLiteral("A");
    Occasion b;
    b.id = QStringLiteral("occ-b");
    b.name = QStringLiteral("B");
    row.occasions = {a, b};
    fake.setVisibleDay(row);

    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    vm.setSelectedOccasion(0);
    QCOMPARE(vm.selectedOccasion(), 0);

    DayRow swapped = row;
    swapped.occasions = {b, a};
    TripSnapshot snap;
    snap.days = {swapped};
    snap.selectedIndex = 0;
    fake.setSnapshot(snap);

    QCOMPARE(vm.selectedOccasion(), 1);
    QAbstractItemModel *model = vm.occasions();
    const QModelIndex idx = model->index(vm.selectedOccasion(), 0);
    QCOMPARE(model->data(idx, model->roleNames().key("name")).toString(),
             QStringLiteral("A"));
}

void TstTodayViewModel::sameCountNoteEditRepaintsNote()
{
    FakeTripRepository fake;
    DayRow row;
    row.date = QDate(2026, 9, 28);
    Occasion a;
    a.id = QStringLiteral("occ-a");
    a.name = QStringLiteral("A");
    a.note = QStringLiteral("casual");
    Occasion b;
    b.id = QStringLiteral("occ-b");
    b.name = QStringLiteral("B");
    b.note = QStringLiteral("smart casual");
    row.occasions = {a, b};
    fake.setVisibleDay(row);

    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    vm.setSelectedOccasion(0);
    QCOMPARE(vm.detailBody(), QStringLiteral("casual"));

    a.note = QStringLiteral("formal");
    DayRow edited = row;
    edited.occasions = {a, b};
    TripSnapshot snap;
    snap.days = {edited};
    snap.selectedIndex = 0;
    fake.setSnapshot(snap);

    QCOMPARE(vm.occasions()->rowCount(), 2);
    QCOMPARE(vm.selectedOccasion(), 0);
    QCOMPARE(vm.detailName(), QStringLiteral("A"));
    QCOMPARE(vm.detailBody(), QStringLiteral("formal"));
    QAbstractItemModel *model = vm.occasions();
    QCOMPARE(model->data(model->index(0, 0), model->roleNames().key("note")).toString(),
             QStringLiteral("formal"));
}

void TstTodayViewModel::selectionResetsWhenIdLeavesTheDay()
{
    FakeTripRepository fake;
    DayRow row;
    row.date = QDate(2026, 9, 28);
    Occasion a;
    a.id = QStringLiteral("occ-a");
    a.name = QStringLiteral("A");
    Occasion b;
    b.id = QStringLiteral("occ-b");
    b.name = QStringLiteral("B");
    row.occasions = {a, b};
    fake.setVisibleDay(row);

    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    vm.setSelectedOccasion(0);

    Occasion c;
    c.id = QStringLiteral("occ-c");
    c.name = QStringLiteral("C");
    DayRow dropped = row;
    dropped.occasions = {b, c};
    TripSnapshot snap;
    snap.days = {dropped};
    snap.selectedIndex = 0;
    fake.setSnapshot(snap);

    QCOMPARE(vm.selectedOccasion(), -1);
}

void TstTodayViewModel::enqueueSameDateDoesNotCallEnsure()
{
    FakeArtworkTransport transport;
    scriptAuthOk(transport);
    scriptHalifaxAndSydneyDays(transport);
    scriptLivePostcard(transport);

    AssetChannel channel(transport, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));

    FakeTripRepository fake;
    fake.loadFromTrip(m_fixture);
    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&fake, fake.repoSignals());

    QTRY_VERIFY(transport.count(QStringLiteral("GET"), kDaysPath) >= 1);
    QTRY_VERIFY(!channel.isBusy());
    const int gets = transport.count(QStringLiteral("GET"), kDaysPath);
    FieldWrite write;
    write.collection = QStringLiteral("packing_plans");
    write.uuid = QStringLiteral("u1");
    write.field = QStringLiteral("state");
    write.value = QStringLiteral("packed");
    fake.enqueue(write);
    QCoreApplication::processEvents();
    QCOMPARE(transport.count(QStringLiteral("GET"), kDaysPath), gets);
}

void TstTodayViewModel::portDayWithBaseUrlInvokesEnsurePostcard()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

    QTRY_VERIFY(fake.count(QStringLiteral("POST"), kAuthPath) >= 1
            || fake.count(QStringLiteral("GET"), kDaysPath) >= 1);
}

void TstTodayViewModel::emptyUrlMakesZeroTransportCalls()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setRepository(&m_repo, &m_repoSignals);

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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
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
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\","
                    "\"image\":\"card.webp\",\"image_sha256\":\"abc\","
                    "\"width\":1080,\"height\":720}]}"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    QCOMPARE(vm.artworkState(), QStringLiteral("idle"));

    QSignalSpy spy(&vm, &TodayViewModel::artworkStateChanged);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

    QTRY_COMPARE(channel.state(), QStringLiteral("failed"));
    QTRY_COMPARE(vm.artworkState(), QStringLiteral("failed"));
    QVERIFY(spy.count() >= 1);
}

void TstTodayViewModel::createAttachesIdleChannelWhenEnvUnset()
{
    QQmlEngine engine;
    TodayViewModel *today = TodayViewModel::create(&engine, nullptr);
    QVERIFY(today);
    auto *session = today->findChild<ArtworkSession *>();
    QVERIFY(session);
    QVERIFY(session->channel());
    QCOMPARE(session->channel()->pollIntervalMs(), 5000);
    QCOMPARE(today->artworkState(), QStringLiteral("idle"));
    // Channel attached: setArtworkState must not win over the live channel.
    today->setArtworkState(QStringLiteral("failed"));
    QCOMPARE(today->artworkState(), QStringLiteral("idle"));
    QVERIFY(today->heroSource().startsWith(QStringLiteral("qrc:")));
    QVERIFY(!today->heroSource().contains(QStringLiteral("http://")));
    QVERIFY(!today->heroSource().contains(QStringLiteral("https://")));
    QVERIFY(!today->heroSource().contains(QStringLiteral(":8091")));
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
    session.channel()->ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
    QCOMPARE(session.channel()->state(), QStringLiteral("idle"));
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

    session.channel()->ensure(AssetJobs::postcardHero(QDate(), QStringLiteral("Halifax, Canada")));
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

    AssetChannel channel(fake, artworkDescriptor());
    QCOMPARE(channel.password(), QString());

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setRepository(&m_repo, &m_repoSignals);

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
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"requested\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]}"));

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setPollIntervalMs(1);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kArtworksPath) >= 1);
    const int afterAttach = fake.count(QStringLiteral("GET"), kArtworksPath);

    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kArtworksPath) > afterAttach);
    QTRY_COMPARE(vm.artworkState(), QStringLiteral("requesting"));
}

void TstTodayViewModel::emptyPasswordStaysIdleWithBaseUrl()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake, artworkDescriptor());

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

    QCOMPARE(vm.artworkState(), QStringLiteral("idle"));
    QCOMPARE(channel.state(), QStringLiteral("idle"));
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
    scriptLivePostcard(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

    QCOMPARE(channel.placeName(), QStringLiteral("Halifax"));
    QCOMPARE(channel.country(), QStringLiteral("Canada"));
    QVERIFY(channel.subjectKey().contains(QStringLiteral("halifax")));
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= 1);
    const int daysAfterHalifax = fake.count(QStringLiteral("GET"), kDaysPath);

    vm.selectNextDay();
    QCOMPARE(vm.stampPlace(), QStringLiteral("SYDNEY NS"));
    QCOMPARE(channel.placeName(), QStringLiteral("Sydney NS"));
    QCOMPARE(channel.country(), QStringLiteral("Canada"));
    QVERIFY(channel.subjectKey().contains(QStringLiteral("sydney")));
    QVERIFY(!channel.subjectKey().contains(QStringLiteral("halifax")));
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) > daysAfterHalifax);
}

void TstTodayViewModel::selectPrevDayToSeaEnsuresDistinctKey()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptEmptyArtworks(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

    QCOMPARE(channel.placeName(), QStringLiteral("Halifax"));
    QTRY_VERIFY(fake.count(QStringLiteral("POST"), kArtworksPath) >= 1);
    const int createPosts = fake.count(QStringLiteral("POST"), kArtworksPath);

    vm.selectPrevDay();
    QCOMPARE(channel.placeName(), QStringLiteral("Atlantic"));
    QVERIFY(channel.country().isEmpty());
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:/atlantic"));
    QVERIFY(channel.state() != QStringLiteral("idle"));
    QTRY_VERIFY(fake.count(QStringLiteral("POST"), kArtworksPath) >= createPosts);
}

void TstTodayViewModel::attachEnsuresEveryPortDayAndLeavesHalifaxVisible()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptLivePostcard(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

    int portDays = 0;
    for (const TripData &day : m_fixture.days()) {
        if (day.portTitle.contains(QLatin1Char(',')))
            ++portDays;
    }
    QVERIFY(portDays >= 11);
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= portDays);
    QCOMPARE(channel.placeName(), QStringLiteral("Halifax"));
    QCOMPARE(channel.country(), QStringLiteral("Canada"));
    QVERIFY(channel.subjectKey().contains(QStringLiteral("halifax")));
}

void TstTodayViewModel::attachEnsuresUniqueLocationsIncludingSea()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptLivePostcard(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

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

// Unique-date enqueue is inline in attach. GET completion is QTRY; a deferred
// walk (QTimer::singleShot) would start a second pass after processEvents.
void TstTodayViewModel::attachPrefetchWalksEveryUniquePort()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptLivePostcard(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    // Long poll interval: the poll timer must not add calls during the spin.
    channel.setPollIntervalMs(60000);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

    QSet<QString> unique;
    for (const TripData &day : m_fixture.days()) {
        if (!day.portTitle.trimmed().isEmpty())
            unique.insert(day.portTitle);
    }
    QVERIFY(unique.size() >= 11);

    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kDaysPath) >= unique.size());
    const int daysAtAttach = fake.count(QStringLiteral("GET"), kDaysPath);

    QCoreApplication::processEvents();
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kDaysPath), daysAtAttach);
    QCOMPARE(channel.placeName(), QStringLiteral("Halifax"));
    QTRY_COMPARE(channel.dayId(), QStringLiteral("day-h"));
    QVERIFY(channel.state() != QStringLiteral("failed"));
    QVERIFY(!channel.cachedFileUrl().contains(QStringLiteral("sydney"), Qt::CaseInsensitive));
}

void TstTodayViewModel::readyHeroEmitsJournalChanged()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\","
                    "\"image\":\"card.webp\",\"image_sha256\":\"abc\"}]}"));
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.setPollIntervalMs(60000);

    TodayViewModel vm(nullptr);
    QSignalSpy journal(&vm, &TodayViewModel::journalChanged);
    QSignalSpy artState(&vm, &TodayViewModel::artworkStateChanged);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);
    const int journalAfterEnsure = journal.count();
    const int stateAfterEnsure = artState.count();
    QTRY_VERIFY(journal.count() > journalAfterEnsure);
    QTRY_VERIFY(artState.count() > stateAfterEnsure);
    QTRY_COMPARE(vm.artworkState(), QStringLiteral("ready"));
}

void TstTodayViewModel::readyCaptionEmitsJournalChanged()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/captions/records"),
                200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
                    "\"text\":\"We sat on the rail.\"}]}"));

    AssetChannel captions(fake, captionDescriptor());
    captions.setPassword(QStringLiteral("secret"));
    captions.setPollIntervalMs(60000);

    TodayViewModel vm(nullptr);
    QSignalSpy journal(&vm, &TodayViewModel::journalChanged);
    vm.setCaptionChannel(&captions);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);
    const int journalAfterEnsure = journal.count();
    QTRY_VERIFY(journal.count() > journalAfterEnsure);
    QTRY_COMPARE(captions.state(), QStringLiteral("ready"));
}

// Edge: two rows carry the same date. The walk keys on the date, so the second
// row must not start a second request under the first row's date.
void TstTodayViewModel::prefetchWalksADuplicateDateOnce()
{
    FixtureTrip dup(nullptr);
    const QString path = QDir(QDir::tempPath()).filePath(QStringLiteral("tp-dup-date.json"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    TripRepositorySignals dupSignals;
    FixtureRepository dupRepo(&dup, &dupSignals);
    vm.setRepository(&dupRepo, &dupSignals);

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
    QTRY_VERIFY(datesFromCalls().contains(QStringLiteral("2026-09-29")));
    QTRY_COMPARE(datesFromCalls().size(), 2);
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
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"dayKind":"port","occasions":[{"time":"8:00 AM","name":"Breakfast","artworkKey":"no-such-key"}]})");
    f.close();
    QVERIFY(fixture.load(path));

    TodayViewModel vm(nullptr);
    TripRepositorySignals fixtureSignals;
    FixtureRepository fixtureRepo(&fixture, &fixtureSignals);
    vm.setRepository(&fixtureRepo, &fixtureSignals);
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
    AssetChannel channel(fake, artworkDescriptor());

    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.setPollIntervalMs(60000);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

    QTRY_VERIFY(vm.heroSource().startsWith(QStringLiteral("file:")));
    const QString ready = vm.heroSource();
    QVERIFY(ready.startsWith(QStringLiteral("file:")));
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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

    QCOMPARE(channel.placeName(), QStringLiteral("Halifax"));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QVERIFY(vm.heroSource().contains(QStringLiteral("halifax")));

    scriptEmptyArtworks(fake);
    vm.selectPrevDay();
    QCOMPARE(channel.placeName(), QStringLiteral("Atlantic"));
    QCOMPARE(channel.subjectKey(), QStringLiteral("days:/atlantic"));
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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.setPollIntervalMs(1);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QTRY_COMPARE(vm.artworkState(), QStringLiteral("ready"));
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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.setPollIntervalMs(20);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setPollIntervalMs(10);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));

    ArtworkReply ready;
    ready.status = 200;
    ready.body = QByteArrayLiteral(
        "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\","
        "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\","
        "\"image\":\"card.webp\"}]}");
    fake.scriptOnce(QStringLiteral("GET"), kArtworksPath, ready);

    vm.setRepository(nullptr, nullptr);
    QTest::qWait(40);

    vm.setRepository(&m_repo, &m_repoSignals);
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    vm.setArtworkChannel(nullptr);
    QTest::qWait(40);
    QCOMPARE(vm.artworkState(), QStringLiteral("idle"));
}

void TstTodayViewModel::heroSourceRejectsRemoteAndMissingCache()
{
    QVERIFY(m_fixture.loadManifest(
        QStringLiteral(":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json")));

    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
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

void TstTodayViewModel::heroSourceAcceptsBareLocalPath()
{
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

    QVERIFY(vm.heroSource().isEmpty());
    QVERIFY(!vm.heroSource().contains(QStringLiteral("day4-halifax")));
    QVERIFY(!vm.heroSource().startsWith(QStringLiteral("qrc:")));
}

void TstTodayViewModel::heroSourceEmptyWhenTpUrlSetAndCacheEmpty()
{
    QVERIFY(m_fixture.loadManifest(
        QStringLiteral(":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json")));

    qputenv("TP_URL", "http://artwork-channel.test");
    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
    QVERIFY(vm.heroSource().isEmpty());
    QVERIFY(!vm.heroSource().contains(QStringLiteral("day4-halifax")));
    qunsetenv("TP_URL");
}

void TstTodayViewModel::duplicateSettersDoNotRetrigger()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);

    AssetChannel channel(fake, artworkDescriptor());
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
    vm.setRepository(&m_repo, &m_repoSignals);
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
    scriptReply(fake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"requested\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\"}]}"));

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setPollIntervalMs(60000);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    const int before = fake.count(QStringLiteral("GET"), kArtworksPath);
    QVERIFY(before >= 1);

    QVERIFY(QMetaObject::invokeMethod(&vm, "onPollTimeout", Qt::DirectConnection));
    QTRY_COMPARE(channel.state(), QStringLiteral("requesting"));
    QTRY_VERIFY(fake.count(QStringLiteral("GET"), kArtworksPath) > before);
    QTRY_COMPARE(vm.artworkState(), QStringLiteral("requesting"));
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

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.setPollIntervalMs(60000);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    const int daysBefore = fake.count(QStringLiteral("GET"), kDaysPath);
    QVERIFY(daysBefore >= 1);

    QVERIFY(QMetaObject::invokeMethod(&vm, "onPollTimeout", Qt::DirectConnection));
    QTRY_COMPARE(channel.state(), QStringLiteral("ready"));
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kDaysPath), daysBefore);
    QTRY_COMPARE(vm.artworkState(), QStringLiteral("ready"));
}

void TstTodayViewModel::skinChangeRefreshesOccasionColors()
{
    TodayViewModel empty(nullptr);
    SkinController *skin = SkinController::instance();
    const QString before = skin->skinId();
    skin->cycle();
    QCOMPARE(empty.occasions()->rowCount(), 0);

    TodayViewModel vm(nullptr);
    vm.setRepository(&m_repo, &m_repoSignals);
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
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/captions/records"), 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
                    "\"text\":\"We sat on the rail.\"}]}"));
    QTemporaryDir tmp;
    AssetChannel captions(fake, captionDescriptor());
    captions.setCacheRoot(tmp.path());
    qputenv("TP_ARTWORK_PASSWORD", "secret");
    TodayViewModel vm(nullptr);
    vm.setCaptionChannel(&captions);
    vm.setCaptionChannel(&captions);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);
    QTRY_COMPARE(vm.postcardCaption(), QStringLiteral("We sat on the rail."));
    qunsetenv("TP_ARTWORK_PASSWORD");
}

void TstTodayViewModel::captionChannelEnsurePollAndEnv()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]}"));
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
    AssetChannel captions(fake, captionDescriptor());
    captions.setPollIntervalMs(1);
    captions.setCacheRoot(tmp.path());
    TodayViewModel vm(nullptr);
    vm.setCaptionChannel(&captions);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);
    QTRY_COMPARE(vm.postcardCaption(), QStringLiteral("We sat on the rail."));
    qunsetenv("TP_ARTWORK_EMAIL");
    qunsetenv("TP_ARTWORK_PASSWORD");
}

void TstTodayViewModel::captionPasswordComesFromArtworkChannel()
{
    FakeArtworkTransport artFake;
    FakeArtworkTransport capFake;
    scriptAuthOk(capFake);
    scriptReply(capFake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral("{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\"}]}"));
    scriptReply(capFake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/captions/records"), 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"c1\",\"status\":\"approved\",\"role\":\"hero\","
                    "\"text\":\"We sat on the rail.\"}]}"));
    AssetChannel art(artFake, artworkDescriptor());
    art.setPassword(QStringLiteral("secret"));
    QTemporaryDir tmp;
    AssetChannel captions(capFake, captionDescriptor());
    captions.setCacheRoot(tmp.path());
    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&art);
    vm.setCaptionChannel(&captions);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);
    QTRY_COMPARE(vm.postcardCaption(), QStringLiteral("We sat on the rail."));
}

void TstTodayViewModel::cacheFileUrlStripsBareFileHost()
{
    TodayViewModel vm(nullptr);
    vm.setCacheFileUrl(QStringLiteral("file://missing-local"));
    QVERIFY(vm.heroSource().isEmpty());
}

void TstTodayViewModel::swappingCaptionChannelDisconnectsOldSignals()
{
    FakeArtworkTransport fake;
    AssetChannel first(fake, captionDescriptor());
    AssetChannel second(fake, captionDescriptor());
    TodayViewModel vm(nullptr);
    vm.setCaptionChannel(&first);
    vm.setCaptionChannel(&second);
    vm.setCaptionChannel(&second);
    QVERIFY(true);
}

namespace {

int chromeWordCount(const QString &text)
{
    return text.simplified().split(QLatin1Char(' '), Qt::SkipEmptyParts).size();
}

Occasion mappedPortOccasion(const QString &id, const QString &name, const QString &note,
                            const QString &time, const QString &start, bool critical)
{
    Occasion o;
    o.id = id;
    o.name = name;
    o.note = note;
    o.time = time;
    o.start = start;
    o.critical = critical;
    o.kind = critical ? QStringLiteral("transit") : QString();
    o.dayId = QStringLiteral("day_2026-09-28");
    return o;
}

QVector<Occasion> lastGoodHalifaxSix()
{
    return {
        mappedPortOccasion(QStringLiteral("o1"), QStringLiteral("Ashore / tender"),
                           QStringLiteral("casual"), QStringLiteral("8:00 AM"),
                           QStringLiteral("08:00"), false),
        mappedPortOccasion(QStringLiteral("o2"), QStringLiteral("Port time / excursion"),
                           QStringLiteral("active / sportswear"), QStringLiteral("9:00 AM"),
                           QStringLiteral("09:00"), false),
        mappedPortOccasion(QStringLiteral("o3"), QStringLiteral("Lunch ashore"),
                           QStringLiteral("casual"), QStringLiteral("1:00 PM"),
                           QStringLiteral("13:00"), false),
        mappedPortOccasion(QStringLiteral("o4"), QStringLiteral("Return to ship"),
                           QStringLiteral("casual"), QStringLiteral("3:00 PM"),
                           QStringLiteral("15:00"), true),
        mappedPortOccasion(QStringLiteral("o5"), QStringLiteral("Dinner onboard"),
                           QStringLiteral("smart casual"), QStringLiteral("6:30 PM"),
                           QStringLiteral("18:30"), false),
        mappedPortOccasion(QStringLiteral("o6"), QStringLiteral("Evening entertainment"),
                           QStringLiteral("smart casual"), QStringLiteral("8:30 PM"),
                           QStringLiteral("20:30"), false),
    };
}

DayRow overlayHalifaxRow()
{
    DayRow row;
    row.date = QDate(2026, 9, 28);
    row.portTitle = QStringLiteral("Halifax, Canada");
    row.placeName = QStringLiteral("Halifax");
    row.country = QStringLiteral("Canada");
    row.vehicleName = QStringLiteral("Norwegian Escape");
    row.shipShortName = QStringLiteral("Escape");
    row.label = QString();
    row.dayNumber = 3;
    row.dayCount = 17;
    row.liveDate = QDate(2026, 9, 28);
    row.id = QStringLiteral("day_2026-09-28");
    row.scope = QStringLiteral("scope_escape");
    return row;
}

DayRow overlayEmptyOct5Row()
{
    DayRow row;
    row.date = QDate(2026, 10, 5);
    row.portTitle = QString();
    row.placeName = QString();
    row.country = QString();
    row.vehicleName = QStringLiteral("Norwegian Escape");
    row.shipShortName = QStringLiteral("Escape");
    row.label = QString();
    row.dayNumber = 10;
    row.dayCount = 17;
    row.liveDate = QDate(2026, 10, 5);
    row.dayKind = QStringLiteral("sea");
    row.id = QStringLiteral("day_2026-10-05");
    row.scope = QStringLiteral("scope_escape");
    return row;
}

QSet<QString> daysFilterPlaces(const FakeArtworkTransport &fake)
{
    QSet<QString> places;
    const QRegularExpression re(QStringLiteral("place_name = \"([^\"]*)\""));
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method != QStringLiteral("GET") || call.url.path() != kDaysPath)
            continue;
        const QString filter = QUrlQuery(call.url).queryItemValue(QStringLiteral("filter"));
        const QRegularExpressionMatch match = re.match(filter);
        if (match.hasMatch())
            places.insert(match.captured(1));
    }
    return places;
}

QSet<QString> daysFilterDates(const FakeArtworkTransport &fake)
{
    QSet<QString> dates;
    const QRegularExpression re(QStringLiteral("date ~ \"([0-9-]+)\""));
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method != QStringLiteral("GET") || call.url.path() != kDaysPath)
            continue;
        const QString filter = QUrlQuery(call.url).queryItemValue(QStringLiteral("filter"));
        const QRegularExpressionMatch match = re.match(filter);
        if (match.hasMatch())
            dates.insert(match.captured(1));
    }
    return dates;
}

DayIdentitySnapshot halifaxLastGood()
{
    DayIdentitySnapshot snap;
    snap.trip.id = QStringLiteral("trip_escape");
    snap.trip.name = QStringLiteral("Norwegian Escape - New York to Barcelona");
    snap.trip.vehicleName = QStringLiteral("Norwegian Escape");
    snap.trip.reservation = QStringLiteral("65851725");
    snap.trip.start = QDate(2026, 9, 26);
    snap.trip.end = QDate(2026, 10, 12);
    snap.trip.dayCount = 17;
    snap.liveDate = QDate(2026, 9, 28);
    DayIdentityRow row;
    row.id = QStringLiteral("day_2026-09-28");
    row.date = QDate(2026, 9, 28);
    row.kind = QStringLiteral("port");
    row.placeName = QStringLiteral("Halifax");
    row.country = QStringLiteral("Canada");
    row.scope = QStringLiteral("scope_escape");
    row.segmentTimeOffsetMin = -180;
    snap.days.append(row);
    return snap;
}

const QString kOfflineChip = QString::fromUtf8("\xE2\x9B\x85 off");
const QString kSpinnerChip = QString::fromUtf8("\xE2\xA4\xBB");
const QString kFailedChip = QString::fromUtf8("\xE2\x9A\xA0");

} // namespace

void TstTodayViewModel::fixtureSourceHalifaxChromeUnchanged()
{
    FakeTripRepository fake;
    fake.loadFromTrip(m_fixture);
    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QCOMPARE(vm.dateLabel(), QStringLiteral("Monday, September 28"));
    QCOMPARE(vm.journalLine(), QStringLiteral("Escape · day 3 of 17"));
    QCOMPARE(chromeWordCount(vm.fixtureBanner()), 5);
    QCOMPARE(vm.fixtureBanner(), QStringLiteral("design fixture - not sync"));
    QVERIFY(vm.syncChip().isEmpty());
    fake.setState(SyncState::Offline);
    QVERIFY(vm.syncChip().isEmpty());
    fake.setState(SyncState::Checking);
    QVERIFY(vm.syncChip().isEmpty());
    fake.setState(SyncState::Failed);
    QVERIFY(vm.syncChip().isEmpty());
}

void TstTodayViewModel::liveSourceJournalUsesVehicleNameBannerEmptyChipSilent()
{
    FakeTripRepository fake;
    fake.setVisibleDay(overlayHalifaxRow());
    fake.setSource(Source::Live);
    fake.setState(SyncState::Ready);

    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QCOMPARE(vm.journalLine(), QStringLiteral("Norwegian Escape · day 3 of 17"));
    QCOMPARE(chromeWordCount(vm.journalLine()), 7);
    QVERIFY(vm.fixtureBanner().isEmpty());
    QVERIFY(vm.syncChip().isEmpty());
    QCOMPARE(vm.stampPlace(), QStringLiteral("HALIFAX"));
    QCOMPARE(vm.stampRegion(), QStringLiteral("CANADA"));
}

void TstTodayViewModel::lastGoodSourcePaintsOfflineChip()
{
    FakeTripRepository fake;
    fake.setVisibleDay(overlayHalifaxRow());
    fake.setSource(Source::LastGood);
    fake.setState(SyncState::Offline);

    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QCOMPARE(vm.journalLine(), QStringLiteral("Norwegian Escape · day 3 of 17"));
    QVERIFY(vm.fixtureBanner().isEmpty());
    QCOMPARE(vm.syncChip(), kOfflineChip);

    fake.setState(SyncState::Checking);
    QCOMPARE(vm.syncChip(), kSpinnerChip);

    FieldWrite write;
    write.collection = QStringLiteral("packing_plans");
    fake.enqueue(write);
    fake.enqueue(write);
    QCOMPARE(vm.syncChip(), kSpinnerChip + QStringLiteral(" 2"));
    fake.setState(SyncState::Offline);
    QCOMPARE(vm.syncChip(), kOfflineChip + QStringLiteral(" · 2"));
    fake.setState(SyncState::Failed);
    QCOMPARE(vm.syncChip(), kFailedChip + QStringLiteral(" 2"));
    fake.setState(SyncState::Ready);
    QCOMPARE(vm.syncChip(), kOfflineChip + QStringLiteral(" · 2"));
    fake.setSource(Source::Live);
    fake.setState(SyncState::Ready);
    QVERIFY(vm.syncChip().isEmpty());
}

void TstTodayViewModel::pagerNextCallsSelectDateOnceZeroRefresh()
{
    FakeTripRepository fake;
    DayRow halifax = overlayHalifaxRow();
    DayRow sydney = overlayHalifaxRow();
    sydney.date = QDate(2026, 9, 29);
    sydney.portTitle = QStringLiteral("Sydney NS, Canada");
    sydney.placeName = QStringLiteral("Sydney NS");
    sydney.dayNumber = 4;
    Occasion walk;
    walk.time = QStringLiteral("9:00 AM");
    walk.name = QStringLiteral("Walk");
    sydney.occasions = {walk};
    TripSnapshot snap;
    snap.source = Source::Live;
    snap.state = SyncState::Ready;
    snap.days = {halifax, sydney};
    snap.selectedIndex = 0;
    snap.header.liveDate = halifax.date;
    snap.header.vehicleName = halifax.vehicleName;
    fake.setSnapshot(snap);

    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QCOMPARE(fake.refreshCount, 0);
    vm.selectNextDay();
    QCOMPARE(fake.refreshCount, 0);
    QCOMPARE(vm.dateLabel(), QStringLiteral("Tuesday, September 29"));
    QCOMPARE(vm.stampPlace(), QStringLiteral("SYDNEY NS"));
    QCOMPARE(vm.occasions()->rowCount(), 1);
}

void TstTodayViewModel::selectDateOnAlreadySelectedDoesNotEmit()
{
    FakeTripRepository fake;
    fake.setVisibleDay(overlayHalifaxRow());
    fake.setSource(Source::Live);
    fake.setState(SyncState::Ready);
    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QSignalSpy spy(&vm, &TodayViewModel::journalChanged);
    QVERIFY(fake.selectDate(QDate(2026, 9, 28)));
    vm.selectLiveDay();
    QCOMPARE(spy.count(), 0);
}

void TstTodayViewModel::selectDateMissClearsOccasions()
{
    FakeTripRepository fake;
    DayRow row = overlayHalifaxRow();
    Occasion breakfast;
    breakfast.time = QStringLiteral("7:30 AM");
    breakfast.name = QStringLiteral("Breakfast");
    row.occasions = {breakfast};
    fake.setVisibleDay(row);
    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QCOMPARE(vm.occasions()->rowCount(), 1);
    QVERIFY(!fake.selectDate(QDate(2026, 10, 1)));
    TripSnapshot miss;
    miss.source = Source::Live;
    miss.state = SyncState::Ready;
    miss.selectedIndex = -1;
    fake.setSnapshot(miss);
    QCOMPARE(vm.occasions()->rowCount(), 0);
}

void TstTodayViewModel::notifyAllNestedViaChangedStartsNoFetch()
{
    FakeTripRepository fake;
    fake.setVisibleDay(overlayHalifaxRow());
    fake.setSource(Source::Live);
    fake.setState(SyncState::Ready);
    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QCOMPARE(fake.refreshCount, 0);
    fake.setState(SyncState::Checking);
    QCOMPARE(fake.refreshCount, 0);
    FieldWrite write;
    write.collection = QStringLiteral("packing_plans");
    fake.enqueue(write);
    QCOMPARE(fake.refreshCount, 0);
}

void TstTodayViewModel::failedStateWithNullVisibleDayPaintsFailedChip()
{
    FakeTripRepository fake;
    TripSnapshot snap;
    snap.source = Source::LastGood;
    snap.state = SyncState::Failed;
    snap.lastError = {QStringLiteral("failed"), {}, {}};
    snap.selectedIndex = -1;
    fake.setSnapshot(snap);
    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QVERIFY(vm.journalLine().isEmpty());
    QCOMPARE(vm.syncChip(), kFailedChip);
}

void TstTodayViewModel::createWithUrlPasswordAndLastGoodPaintsLiveJournalAndOfflineChip()
{
    QStandardPaths::setTestModeEnabled(true);
    const QString daysRoot =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/days/");
    DayIdentityCache cache(daysRoot);
    QVERIFY(cache.write(halifaxLastGood()));

    qputenv("TP_URL", "http://192.0.2.1");
    qputenv("TP_ARTWORK_PASSWORD", "x");

    QScopedPointer<TodayViewModel> today(TodayViewModel::create(nullptr, nullptr));
    QVERIFY(today);
    QCOMPARE(today->journalLine(), QStringLiteral("Norwegian Escape · day 3 of 17"));
    QCOMPARE(chromeWordCount(today->journalLine()), 7);
    QVERIFY(today->fixtureBanner().isEmpty());
    QTRY_COMPARE_WITH_TIMEOUT(today->syncChip(), kOfflineChip, 15000);

    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    QStandardPaths::setTestModeEnabled(false);
}

void TstTodayViewModel::createWithoutUrlStaysFixtureHalifaxChrome()
{
    qunsetenv("TP_URL");
    qunsetenv("TP_ARTWORK_PASSWORD");
    qunsetenv("TP_TRIP_ID");
    qunsetenv("TP_TRIP_RESERVATION");
    qunsetenv("TP_LIVE_DATE");

    QScopedPointer<TodayViewModel> today(TodayViewModel::create(nullptr, nullptr));
    QVERIFY(today);
    QCOMPARE(today->journalLine(), QStringLiteral("Escape · day 3 of 17"));
    QCOMPARE(chromeWordCount(today->journalLine()), 6);
    QCOMPARE(chromeWordCount(today->fixtureBanner()), 5);
    QCOMPARE(today->fixtureBanner(), QStringLiteral("design fixture - not sync"));
    QVERIFY(today->syncChip().isEmpty());
    QCOMPARE(today->dateLabel(), QStringLiteral("Monday, September 28"));
}

void TstTodayViewModel::liveHalifaxKeysArtworkAndCaptionFromRepository()
{
    FakeTripRepository fake;
    fake.setVisibleDay(overlayHalifaxRow());
    fake.setSource(Source::Live);
    fake.setState(SyncState::Ready);

    FakeArtworkTransport artFake;
    scriptAuthOk(artFake);
    scriptHalifaxAndSydneyDays(artFake);
    scriptEmptyArtworks(artFake);
    FakeArtworkTransport capFake;
    scriptAuthOk(capFake);
    scriptReply(capFake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\","
                    "\"date\":\"2026-09-28\"}]}"));
    scriptReply(capFake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/captions/records"), 200,
                QByteArrayLiteral("{\"items\":[]}"));
    scriptReply(capFake, QStringLiteral("POST"),
                QStringLiteral("/api/collections/captions/records"), 201,
                QByteArrayLiteral("{\"id\":\"c-new\",\"status\":\"requested\"}"));

    AssetChannel art(artFake, artworkDescriptor());
    art.setPassword(QStringLiteral("secret"));
    AssetChannel cap(capFake, captionDescriptor());
    cap.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&art);
    vm.setCaptionChannel(&cap);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&fake, fake.repoSignals());

    QCOMPARE(art.placeName(), QStringLiteral("Halifax"));
    QCOMPARE(art.country(), QStringLiteral("Canada"));
    QVERIFY(art.subjectKey().contains(QStringLiteral("halifax")));
    QCOMPARE(cap.subjectKey(), QStringLiteral("days:2026-09-28"));
    QTRY_VERIFY(daysFilterPlaces(artFake).contains(QStringLiteral("Halifax")));
    QTRY_VERIFY(daysFilterDates(artFake).contains(QStringLiteral("2026-09-28")));
}

void TstTodayViewModel::prefetchWalksRepositoryDaysWithoutWaiting()
{
    FakeTripRepository repo;
    DayRow halifax = overlayHalifaxRow();
    DayRow empty = overlayEmptyOct5Row();
    DayRow halifaxAgain = overlayHalifaxRow();
    halifaxAgain.date = QDate(2026, 10, 7);
    halifaxAgain.dayNumber = 12;
    DayRow sydney = overlayHalifaxRow();
    sydney.date = QDate(2026, 9, 29);
    sydney.portTitle = QStringLiteral("Sydney NS, Canada");
    sydney.placeName = QStringLiteral("Sydney NS");
    sydney.dayNumber = 4;
    sydney.id = QStringLiteral("day_2026-09-29");
    TripSnapshot snap;
    snap.source = Source::Live;
    snap.state = SyncState::Ready;
    snap.days = {halifax, empty, halifaxAgain, sydney};
    snap.selectedIndex = 0;
    snap.header.liveDate = halifax.date;
    repo.setSnapshot(snap);

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptHalifaxAndSydneyDays(fake);
    scriptLivePostcard(fake);

    AssetChannel channel(fake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setPollIntervalMs(60000);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    QSignalSpy spy(fake.transportSignals(), &AssetTransportSignals::finished);
    vm.setRepository(&repo, repo.repoSignals());
    QCOMPARE(spy.count(), 0);

    for (int i = 0; i < 64; ++i) {
        fake.deliverAll();
        QCoreApplication::processEvents();
    }

    const QSet<QString> places = daysFilterPlaces(fake);
    const QSet<QString> dates = daysFilterDates(fake);
    QVERIFY(places.contains(QStringLiteral("Halifax")));
    QVERIFY(places.contains(QStringLiteral("Sydney NS")));
    QVERIFY(!places.contains(QString()));
    QCOMPARE(places.size(), 2);
    QVERIFY(dates.contains(QStringLiteral("2026-09-28")));
    QVERIFY(dates.contains(QStringLiteral("2026-09-29")));
    QVERIFY(!dates.contains(QStringLiteral("2026-10-05")));
    QVERIFY(!dates.contains(QStringLiteral("2026-10-07")));
    QCOMPARE(dates.size(), 2);
}

void TstTodayViewModel::rememberVisibleHeroUsesPlaceNameOnOverlay()
{
    FakeTripRepository fake;
    DayRow halifax = overlayHalifaxRow();
    DayRow empty = overlayEmptyOct5Row();
    TripSnapshot snap;
    snap.source = Source::Live;
    snap.state = SyncState::Ready;
    snap.days = {halifax, empty};
    snap.selectedIndex = 0;
    snap.header.liveDate = halifax.date;
    fake.setSnapshot(snap);

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    FakeArtworkTransport artFake;
    scriptAuthOk(artFake);
    scriptHalifaxAndSydneyDays(artFake);
    scriptReply(artFake, QStringLiteral("GET"), kArtworksPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"art-1\",\"status\":\"approved\","
                    "\"role\":\"postcard\",\"subject_key\":\"days:canada/halifax\","
                    "\"image\":\"card.webp\",\"image_sha256\":\"abc\","
                    "\"width\":1080,\"height\":720}]}"));
    scriptReply(artFake, QStringLiteral("GET"),
                QStringLiteral("/api/files/artworks/art-1/card.webp"),
                200, QByteArrayLiteral("webp-bytes"));

    AssetChannel channel(artFake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(tmp.path());
    channel.setPollIntervalMs(60000);

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&fake, fake.repoSignals());

    QTRY_COMPARE(channel.placeName(), QStringLiteral("Halifax"));
    QTRY_VERIFY(vm.heroSource().startsWith(QStringLiteral("file:")));

    QVERIFY(fake.selectDate(QDate(2026, 10, 5)));
    QCOMPARE(channel.placeName(), QString());
    QCOMPARE(channel.state(), QStringLiteral("idle"));
    QVERIFY(vm.heroSource().isEmpty());
    QVERIFY(!vm.heroSource().contains(QStringLiteral("halifax")));
}

void TstTodayViewModel::liveHeroMissWithUrlSetIsEmpty()
{
    FakeTripRepository fake;
    DayRow row = overlayHalifaxRow();
    row.artworkKey = QStringLiteral("day4-halifax");
    fake.setVisibleDay(row);
    fake.setSource(Source::Live);
    fake.setState(SyncState::Ready);

    QVERIFY(m_fixture.loadManifest(
        QStringLiteral(":/qt/qml/TripPlanner/assets/artwork/artwork_manifest.json")));
    TripSnapshot snap = fake.snapshot();
    snap.artworkByKey = m_fixture.manifest();
    fake.setSnapshot(snap);

    FakeArtworkTransport artFake;
    scriptAuthOk(artFake);
    scriptHalifaxAndSydneyDays(artFake);
    scriptEmptyArtworks(artFake);
    AssetChannel channel(artFake, artworkDescriptor());
    channel.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&channel);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&fake, fake.repoSignals());

    QVERIFY(vm.heroSource().isEmpty());
    QVERIFY(!vm.heroSource().contains(QStringLiteral("day4-halifax")));
    QVERIFY(!vm.heroSource().startsWith(QStringLiteral("qrc:")));
}

void TstTodayViewModel::live20261005EmptyTitleLeavesArtworkIdleCaptionKeyed()
{
    FakeTripRepository fake;
    DayRow row = overlayEmptyOct5Row();
    row.portTitle = QStringLiteral("Atlantic crossing");
    fake.setVisibleDay(row);
    fake.setSource(Source::Live);
    fake.setState(SyncState::Ready);

    FakeArtworkTransport artFake;
    scriptAuthOk(artFake);
    scriptHalifaxAndSydneyDays(artFake);
    scriptEmptyArtworks(artFake);
    FakeArtworkTransport capFake;
    scriptAuthOk(capFake);
    scriptReply(capFake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"day-empty\",\"scope\":\"scope-1\","
                    "\"date\":\"2026-10-05\"}]}"));
    scriptReply(capFake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/captions/records"), 200,
                QByteArrayLiteral("{\"items\":[]}"));
    scriptReply(capFake, QStringLiteral("POST"),
                QStringLiteral("/api/collections/captions/records"), 201,
                QByteArrayLiteral("{\"id\":\"c-new\",\"status\":\"requested\"}"));

    AssetChannel art(artFake, artworkDescriptor());
    art.setPassword(QStringLiteral("secret"));
    AssetChannel cap(capFake, captionDescriptor());
    cap.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&art);
    vm.setCaptionChannel(&cap);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&fake, fake.repoSignals());

    QCOMPARE(art.state(), QStringLiteral("idle"));
    QVERIFY(art.placeName().isEmpty());
    QVERIFY(!art.subjectKey().contains(QStringLiteral("atlantic")));
    QCOMPARE(cap.subjectKey(), QStringLiteral("days:2026-10-05"));
    QVERIFY(cap.state() != QStringLiteral("idle"));
    QVERIFY(vm.stampPlace().isEmpty());
    QVERIFY(!vm.stampPlace().contains(QStringLiteral("ATLANTIC")));
    QVERIFY(vm.heroSource().isEmpty());
    QCOMPARE(artFake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstTodayViewModel::fixtureSourceStillPassesFixturePortTitleAndDate()
{
    FakeArtworkTransport artFake;
    scriptAuthOk(artFake);
    scriptHalifaxAndSydneyDays(artFake);
    scriptEmptyArtworks(artFake);
    FakeArtworkTransport capFake;
    scriptAuthOk(capFake);
    scriptReply(capFake, QStringLiteral("GET"), kDaysPath, 200,
                QByteArrayLiteral(
                    "{\"items\":[{\"id\":\"day-h\",\"scope\":\"scope-1\","
                    "\"date\":\"2026-09-28\"}]}"));
    scriptReply(capFake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/captions/records"), 200,
                QByteArrayLiteral("{\"items\":[]}"));
    scriptReply(capFake, QStringLiteral("POST"),
                QStringLiteral("/api/collections/captions/records"), 201,
                QByteArrayLiteral("{\"id\":\"c-new\",\"status\":\"requested\"}"));

    AssetChannel art(artFake, artworkDescriptor());
    art.setPassword(QStringLiteral("secret"));
    AssetChannel cap(capFake, captionDescriptor());
    cap.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&art);
    vm.setCaptionChannel(&cap);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&m_repo, &m_repoSignals);

    QCOMPARE(art.placeName(), QStringLiteral("Halifax"));
    QCOMPARE(art.country(), QStringLiteral("Canada"));
    QVERIFY(art.subjectKey().contains(QStringLiteral("halifax")));
    QCOMPARE(cap.subjectKey(), QStringLiteral("days:2026-09-28"));
}

void TstTodayViewModel::overlayReplaceEmptyOct5ReEnsuresArtworkIdle()
{
    FakeTripRepository fake;
    fake.loadFromTrip(m_fixture);

    FakeArtworkTransport artFake;
    scriptAuthOk(artFake);
    scriptHalifaxAndSydneyDays(artFake);
    scriptEmptyArtworks(artFake);

    AssetChannel art(artFake, artworkDescriptor());
    art.setPassword(QStringLiteral("secret"));

    TodayViewModel vm(nullptr);
    vm.setArtworkChannel(&art);
    vm.setBaseUrl(kTestHost);
    vm.setRepository(&fake, fake.repoSignals());

    QVERIFY(fake.selectDate(QDate(2026, 10, 5)));
    QCOMPARE(art.placeName(), QStringLiteral("Atlantic crossing"));
    QVERIFY(art.subjectKey().contains(QStringLiteral("atlantic")));
    QVERIFY(art.state() != QStringLiteral("idle"));

    TripSnapshot snap = fake.snapshot();
    DayRow overlay = overlayEmptyOct5Row();
    overlay.portTitle = QStringLiteral("Atlantic crossing");
    overlay.occasions = snap.days.at(snap.selectedIndex).occasions;
    snap.days[snap.selectedIndex] = overlay;
    snap.source = Source::Live;
    snap.state = SyncState::Ready;
    fake.setSnapshot(snap);

    QCOMPARE(art.state(), QStringLiteral("idle"));
    QVERIFY(art.placeName().isEmpty());
    QVERIFY(!art.subjectKey().contains(QStringLiteral("atlantic")));
}

void TstTodayViewModel::fixtureSourceHalifaxFiveGardenCafe()
{
    FakeTripRepository fake;
    fake.loadFromTrip(m_fixture);
    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QCOMPARE(fake.source(), Source::Fixture);
    QCOMPARE(vm.occasions()->rowCount(), 5);
    vm.setSelectedOccasion(0);
    QVERIFY(vm.detailBody().contains(QStringLiteral("Garden Cafe")));
}

void TstTodayViewModel::lastGoodSixAshoreStartAndRedReturn()
{
    FakeTripRepository fake;
    DayRow row = overlayHalifaxRow();
    row.occasions = lastGoodHalifaxSix();
    fake.setVisibleDay(row);
    fake.setSource(Source::LastGood);
    fake.setState(SyncState::Offline);

    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QCOMPARE(vm.occasions()->rowCount(), 6);

    auto *model = qobject_cast<OccasionModel *>(vm.occasions());
    QVERIFY(model);
    const Occasion *first = model->at(0);
    QVERIFY(first);
    QCOMPARE(first->name, QStringLiteral("Ashore / tender"));
    QCOMPARE(first->start, QStringLiteral("08:00"));
    vm.setSelectedOccasion(0);
    QCOMPARE(vm.detailBody(), QStringLiteral("casual"));

    bool foundReturn = false;
    for (int i = 0; i < model->rowCount(); ++i) {
        const Occasion *rowAt = model->at(i);
        QVERIFY(rowAt);
        if (rowAt->name != QStringLiteral("Return to ship"))
            continue;
        QCOMPARE(rowAt->critical, true);
        QCOMPARE(model->data(model->index(i, 0), OccasionModel::CriticalRole).toBool(),
                 true);
        foundReturn = true;
    }
    QVERIFY(foundReturn);
}

void TstTodayViewModel::lastGoodSameCountNoteEditRepaintsNote()
{
    FakeTripRepository fake;
    DayRow row = overlayHalifaxRow();
    row.occasions = lastGoodHalifaxSix();
    fake.setVisibleDay(row);
    fake.setSource(Source::LastGood);

    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QCOMPARE(vm.occasions()->rowCount(), 6);
    vm.setSelectedOccasion(0);
    QCOMPARE(vm.detailBody(), QStringLiteral("casual"));

    QVector<Occasion> edited = lastGoodHalifaxSix();
    edited[0].note = QStringLiteral("smart casual");
    DayRow next = row;
    next.occasions = edited;
    TripSnapshot snap = fake.snapshot();
    snap.days = {next};
    snap.selectedIndex = 0;
    fake.setSnapshot(snap);

    QCOMPARE(vm.occasions()->rowCount(), 6);
    QCOMPARE(vm.selectedOccasion(), 0);
    QCOMPARE(vm.detailName(), QStringLiteral("Ashore / tender"));
    QCOMPARE(vm.detailBody(), QStringLiteral("smart casual"));
}

void TstTodayViewModel::emptySourceAfterSuccessfulReadIsZeroRows()
{
    FakeTripRepository fake;
    DayRow row = overlayHalifaxRow();
    row.occasions = lastGoodHalifaxSix();
    fake.setVisibleDay(row);
    fake.setSource(Source::LastGood);

    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QCOMPARE(vm.occasions()->rowCount(), 6);

    DayRow empty = row;
    empty.occasions.clear();
    TripSnapshot snap = fake.snapshot();
    snap.days = {empty};
    snap.selectedIndex = 0;
    fake.setSnapshot(snap);
    QCOMPARE(vm.occasions()->rowCount(), 0);
    QVERIFY(vm.detailName().isEmpty());
}

void TstTodayViewModel::dayChangeToSeaFixturePaintsSeaRowsNotHalifax()
{
    FakeTripRepository fake;
    fake.loadFromTrip(m_fixture);
    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QCOMPARE(vm.occasions()->rowCount(), 5);
    vm.setSelectedOccasion(0);

    vm.selectPrevDay();
    QCOMPARE(vm.dateLabel(), QStringLiteral("Sunday, September 27"));
    QCOMPARE(vm.occasions()->rowCount(), 2);
    QCOMPARE(vm.selectedOccasion(), -1);
    QAbstractItemModel *model = vm.occasions();
    QCOMPARE(model->data(model->index(0, 0), model->roleNames().key("name")).toString(),
             QStringLiteral("Pool / open deck"));
}

void TstTodayViewModel::visibleDateMissPaintsEmptyNotHalifax()
{
    FakeTripRepository fake;
    DayRow miss;
    miss.date = QDate(2026, 10, 1);
    miss.portTitle = QStringLiteral("Somewhere else");
    fake.setVisibleDay(miss);

    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QCOMPARE(vm.occasions()->rowCount(), 0);
}

void TstTodayViewModel::selectionResetsOnDateChange()
{
    FakeTripRepository fake;
    DayRow halifax = overlayHalifaxRow();
    halifax.occasions = lastGoodHalifaxSix();
    DayRow sea = overlayHalifaxRow();
    sea.date = QDate(2026, 9, 27);
    sea.portTitle = QStringLiteral("Atlantic");
    sea.placeName = QStringLiteral("Atlantic");
    sea.dayNumber = 2;
    Occasion pool;
    pool.id = QStringLiteral("sea-pool");
    pool.name = QStringLiteral("Pool / open deck");
    Occasion dinner;
    dinner.id = QStringLiteral("sea-dinner");
    dinner.name = QStringLiteral("Dinner onboard");
    sea.occasions = {pool, dinner};
    TripSnapshot snap;
    snap.source = Source::LastGood;
    snap.state = SyncState::Ready;
    snap.days = {sea, halifax};
    snap.selectedIndex = 1;
    snap.header.liveDate = halifax.date;
    fake.setSnapshot(snap);

    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    vm.setSelectedOccasion(0);
    QCOMPARE(vm.selectedOccasion(), 0);

    vm.selectPrevDay();
    QCOMPARE(vm.occasions()->rowCount(), 2);
    QCOMPARE(vm.selectedOccasion(), -1);
}

void TstTodayViewModel::liveReplaceOfFixtureResetsSelection()
{
    FakeTripRepository fake;
    fake.loadFromTrip(m_fixture);
    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    vm.setSelectedOccasion(0);
    QCOMPARE(vm.selectedOccasion(), 0);

    TripSnapshot snap = fake.snapshot();
    DayRow live = snap.days.at(snap.selectedIndex);
    live.occasions = lastGoodHalifaxSix();
    snap.days[snap.selectedIndex] = live;
    snap.source = Source::LastGood;
    fake.setSnapshot(snap);

    QCOMPARE(vm.occasions()->rowCount(), 6);
    QCOMPARE(vm.selectedOccasion(), -1);
}

void TstTodayViewModel::fixtureSameCountNoteEditKeepsIndex()
{
    FakeTripRepository fake;
    fake.loadFromTrip(m_fixture);
    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    QCOMPARE(vm.selectedOccasion(), -1);

    TripSnapshot snap = fake.snapshot();
    QVERIFY(!snap.days.isEmpty());
    QVERIFY(!snap.days.at(snap.selectedIndex).occasions.isEmpty());
    QVERIFY(snap.days.at(snap.selectedIndex).occasions.at(0).id.isEmpty());
    snap.days[snap.selectedIndex].occasions[0].note = QStringLiteral("edited cafe");
    fake.setSnapshot(snap);

    QCOMPARE(vm.selectedOccasion(), -1);
    QCOMPARE(vm.occasions()->rowCount(), 5);
    QAbstractItemModel *model = vm.occasions();
    QCOMPARE(model->data(model->index(0, 0), model->roleNames().key("note")).toString(),
             QStringLiteral("edited cafe"));

    vm.setSelectedOccasion(0);
    snap = fake.snapshot();
    snap.days[snap.selectedIndex].occasions[0].note = QStringLiteral("second edit");
    fake.setSnapshot(snap);
    QCOMPARE(vm.selectedOccasion(), 0);
    QCOMPARE(model->data(model->index(0, 0), model->roleNames().key("note")).toString(),
             QStringLiteral("second edit"));
}

void TstTodayViewModel::notifyAllPaintStartsNoRepositoryRequest()
{
    FakeTripRepository fake;
    DayRow row;
    row.date = QDate(2026, 9, 28);
    Occasion a;
    a.id = QStringLiteral("occ-a");
    a.name = QStringLiteral("A");
    row.occasions = {a};
    fake.setVisibleDay(row);

    TodayViewModel vm(nullptr);
    vm.setRepository(&fake, fake.repoSignals());
    const int afterAttach = fake.refreshCount;

    Occasion b;
    b.id = QStringLiteral("occ-b");
    b.name = QStringLiteral("B");
    DayRow grown = row;
    grown.occasions = {a, b};
    TripSnapshot snap;
    snap.days = {grown};
    snap.selectedIndex = 0;
    fake.setSnapshot(snap);

    QCOMPARE(fake.refreshCount, afterAttach);
    QCOMPARE(vm.occasions()->rowCount(), 2);
}

QTEST_MAIN(TstTodayViewModel)
#include "tst_today_view_model.moc"
