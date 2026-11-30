// Brief 10 seam 3b: DayTripRepository owns source order (K5) and the pager.
// Fake transport only. No Network module on this binary (K18).
#include "TpNoModalDialogs.h"
#include "TpSegmentScript.h"
#include "TpSyncPack.h"

#include <QtTest>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTimeZone>

#include "AssetChannel.h"
#include "DayIdentityCache.h"
#include "DayIdentityDescriptor.h"
#include "DayIdentityProject.h"
#include "DayTripRepository.h"
#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "PackingDescriptor.h"
#include "SyncPushChannel.h"
#include "fake/FakeArtworkTransport.h"
#include "store/DeviceStore.h"
#include "sync/SyncedCollections.h"
#include "sync/WriteProject.h"
#include "sync/WriteQueue.h"

#include <kvp/sync/registry.h>

class TstDayTripRepository : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void idleChannelServesTheFixtureAndReadsNoCache();
    void firstConfiguredReadStartsOneRefreshAndNoMore();
    void liveRowsBecomeTheVisibleDayAndTagTheSourceLive();
    void liveRowsCarryTheJournalChromeAndEmptyTheBanner();
    void liveRowsWithoutVehicleNameLeaveVehicleNameEmpty();
    void liveRowCarriesShipTimeOffsetAndScope();
    void liveRowWithoutAServerOffsetLeavesItAbsent();
    void lastGoodRowsTagTheSourceLastGoodOnAFailedFetch();
    void offlineKeepsLastGoodAndReportsOffline();
    void anEmptyLiveListLeavesTheFixture();
    void changedFiresWhenTheLiveListLands();

    void pagerWalksTheLiveListAndStartsNoRequest();
    void selectDateSyncsTheFixtureSoOccasionsFollow();
    void selectDateMissKeepsTheDayAndEmptiesOccasions();
    void selectLiveDayReturnsToTheLiveDate();
    void pagerFallsBackToTheFixtureWhenIdle();

    void refreshKeepsTheSelectedDateWhenItSurvives();
    void refreshJumpsToTheLiveDateWhenTheSelectedDayIsGone();

    void stateMapsTheChannelState_data();
    void stateMapsTheChannelState();
    void lastErrorIsNonemptyOnlyWhenFailed();
    void writesAreRefusedAndChecklistFollowsTheFixture();
    void aWriteReachesTheQueueOnceOneIsInstalled();
    void theRepositoryRefusesWhateverTheQueueRefuses();
    void theEnvelopeCarriesTheMomentOfTheEdit();

    // Brief 10 PR 5: one calendar getter, whichever source is serving.
    void daysServeTheLiveCalendarAsDomainRows();
    void daysFallBackToTheFixtureCalendarWhenIdle();

    // Brief 12 PR 6, seam 3: rowFrom is the live path's one parse site.
    void liveRowCarriesTheCallWindowAsMinutes();
    void aDroppedClockStaysAbsentAndMidnightStaysEngaged();
    void anUnpaddedOrOutOfRangeClockIsAbsent();
    void aLiveIncompletePortRowKeepsTheFixtureSentenceOffTheRow();

    void packingWithoutAChannelStaysIdle();
    void packingRefreshReadsPlansAndEditors();
    void aPackTapQueuesAnItemStatesWriteOnThePlanRow();
    void theQueuedStateSurvivesTheServersNextAnswer();
    void withNoWriteQueueThePackIsReadOnly();
    void aPackTapReachesTheServerAndSettles();
    void aTapMadeOfflineGoesOutOnTheNextRefresh();

private:
    FixtureTrip *m_trip{nullptr};
};

namespace {

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kTripsPath = QStringLiteral("/api/collections/trips/records");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");
const QString kHost = QStringLiteral("http://day-repository.test");

const QDate kStart(2026, 9, 26);
const QDate kHalifax(2026, 9, 28);
const QDate kSydney(2026, 9, 29);

void scriptReply(FakeArtworkTransport &fake, const QString &method, const QString &path,
                 int status, const QByteArray &body)
{
    ArtworkReply reply;
    reply.status = status;
    reply.body = body;
    fake.script(method, path, reply);
}

QJsonObject escapeTripJson()
{
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip-escape"));
    trip.insert(QStringLiteral("name"), QStringLiteral("Escape crossing"));
    trip.insert(QStringLiteral("ship"), QStringLiteral("Norwegian Escape"));
    trip.insert(QStringLiteral("reservation"), QStringLiteral("65851725"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    trip.insert(QStringLiteral("end"), QStringLiteral("2026-10-12"));
    return trip;
}

QJsonObject dayJson(const QString &id, const QString &date, const QString &kind,
                    const QString &port, const QString &country, int offset = 0)
{
    QJsonObject day;
    day.insert(QStringLiteral("id"), id);
    day.insert(QStringLiteral("date"), date);
    day.insert(QStringLiteral("kind"), kind);
    day.insert(QStringLiteral("place_name"), port);
    day.insert(QStringLiteral("country"), country);
    day.insert(QStringLiteral("scope"), QStringLiteral("scope-escape"));
    day.insert(QStringLiteral("segment_time_offset_min"), offset);
    return day;
}

/// Three days, so the pager has a previous, a live, and a next.
QJsonArray threeDays()
{
    QJsonArray items;
    items.append(dayJson(QStringLiteral("day-01"), QStringLiteral("2026-09-26"),
                         QStringLiteral("embark"), QStringLiteral("New York"),
                         QStringLiteral("USA")));
    items.append(dayJson(QStringLiteral("day-03"), QStringLiteral("2026-09-28"),
                         QStringLiteral("port"), QStringLiteral("Halifax"),
                         QStringLiteral("Canada"), 360));
    items.append(dayJson(QStringLiteral("day-04"), QStringLiteral("2026-09-29"),
                         QStringLiteral("port"), QStringLiteral("Sydney NS"),
                         QStringLiteral("Canada")));
    return items;
}

/// The same three days, but the server never gave Halifax an offset. C13
/// (tdd-01 6.4.3): that row must reach DayRow as nullopt, not as an engaged 0
/// no caller can tell apart from a genuine UTC day.
QJsonArray threeDaysNoOffsetOnHalifax()
{
    QJsonArray items = threeDays();
    QJsonObject halifax = items.at(1).toObject();
    halifax.remove(QStringLiteral("segment_time_offset_min"));
    items.replace(1, halifax);
    return items;
}

/// Brief 12 K10: the seven call-time keys, spelled the way `days` spells them.
QJsonObject withCallWindow(QJsonObject day, const QString &arrival,
                           const QString &gangwayOpen, const QString &allAboard,
                           bool tender = false, int tenderOut = 0,
                           int tenderBack = 0, int queue = 0)
{
    day.insert(QStringLiteral("arrival"), arrival);
    day.insert(QStringLiteral("gangway_open"), gangwayOpen);
    day.insert(QStringLiteral("all_aboard"), allAboard);
    day.insert(QStringLiteral("tender"), tender);
    day.insert(QStringLiteral("tender_out_min"), tenderOut);
    day.insert(QStringLiteral("tender_back_min"), tenderBack);
    day.insert(QStringLiteral("gangway_queue_min"), queue);
    return day;
}

/// threeDays(), with the first day turned into a sea day carrying the empty
/// defaults and Halifax carrying the given window. Both shapes are in one live
/// list on purpose: K6 says a hide on one date must not disturb another.
QJsonArray calendarWithHalifaxWindow(const QString &arrival, const QString &gangwayOpen,
                                     const QString &allAboard, bool tender = false,
                                     int tenderOut = 0, int tenderBack = 0, int queue = 0)
{
    QJsonArray items = threeDays();
    QJsonObject sea = items.at(0).toObject();
    sea.insert(QStringLiteral("kind"), QStringLiteral("sea"));
    items.replace(0, withCallWindow(sea, QString(), QString(), QString()));
    items.replace(1, withCallWindow(items.at(1).toObject(), arrival, gangwayOpen,
                                    allAboard, tender, tenderOut, tenderBack, queue));
    return items;
}

/// The K3 sentence, built from code points so this file stays ASCII.
QString ashoreSentence(const QString &open, const QString &close)
{
    return QStringLiteral("ashore ") + open + QLatin1Char(' ') + QChar(0x2013)
        + QLatin1Char(' ') + close;
}

QByteArray listBody(const QJsonArray &items)
{
    QJsonObject body;
    body.insert(QStringLiteral("page"), 1);
    body.insert(QStringLiteral("perPage"), 50);
    body.insert(QStringLiteral("totalPages"), 1);
    body.insert(QStringLiteral("totalItems"), items.size());
    body.insert(QStringLiteral("items"), items);
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

void scriptCalendar(FakeArtworkTransport &fake, const QJsonArray &days)
{
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}"));
    QJsonArray trips;
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, listBody(trips));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(days));
    // K-12: the sailing leg every day of this calendar sits inside, so the
    // journal names "Norwegian Escape" the way trips.ship used to say it.
    TpSegmentScript::scriptEscapeSail(fake);
}

void configure(AssetChannel &channel, const QString &cacheRoot)
{
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(cacheRoot);
    channel.setLiveDateOverride(kHalifax);
}

QJsonArray escapeSegmentItems()
{
    QJsonObject sail;
    sail.insert(QStringLiteral("id"), QStringLiteral("seg-sail"));
    sail.insert(QStringLiteral("kind"), QStringLiteral("sail"));
    sail.insert(QStringLiteral("start"), QStringLiteral("2026-09-26 00:00:00.000Z"));
    sail.insert(QStringLiteral("end"), QStringLiteral("2026-10-12 00:00:00.000Z"));
    sail.insert(QStringLiteral("vehicle_name"), QStringLiteral("Norwegian Escape"));
    QJsonArray items;
    items.append(sail);
    return items;
}

void writeLastGood(const QString &root)
{
    const DayIdentitySnapshot snapshot = DayIdentityProject::projectSnapshot(
        escapeTripJson(), threeDays(), escapeSegmentItems(), kHalifax);
    DayIdentityCache cache(root);
    const bool ok = cache.write(snapshot);
    Q_ASSERT(ok);
    Q_UNUSED(ok);
}

} // namespace

void TstDayTripRepository::init()
{
    if (!m_trip) {
        m_trip = new FixtureTrip(this);
        QVERIFY(m_trip->load(QStringLiteral(TP_FIXTURE_JSON)));
    }
    QVERIFY(m_trip->selectDate(kHalifax));
}

void TstDayTripRepository::idleChannelServesTheFixtureAndReadsNoCache()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    FakeArtworkTransport fake;
    AssetChannel channel(fake, kDayIdentityDescriptor);
    channel.setCacheRoot(dir.path()); // no url, no password: K6 idle
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);

    QCOMPARE(repo.source(), Source::Fixture);
    QCOMPARE(repo.state(), SyncState::Idle);
    QVERIFY(repo.visibleDay() != nullptr);
    QCOMPARE(repo.visibleDay()->date, kHalifax);
    QCOMPARE(repo.visibleDay()->portName, QStringLiteral("Halifax"));
    QCOMPARE(repo.snapshot().visible.label, QStringLiteral("design fixture - not sync"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstDayTripRepository::firstConfiguredReadStartsOneRefreshAndNoMore()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptCalendar(fake, threeDays());

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);

    QCOMPARE(fake.calls().size(), 0); // construction reads nothing
    (void)repo.snapshot();
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    // K2: the read returned before the transport answered.
    QCOMPARE(repo.state(), SyncState::Checking);
    QCOMPARE(repo.source(), Source::Fixture);

    (void)repo.snapshot();
    (void)repo.visibleDay();
    (void)repo.occasions();
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
}

void TstDayTripRepository::liveRowsBecomeTheVisibleDayAndTagTheSourceLive()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, threeDays());

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);

    QCOMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.visibleDay() != nullptr);
    QCOMPARE(repo.visibleDay()->date, kHalifax);
    QCOMPARE(repo.visibleDay()->portName, QStringLiteral("Halifax"));
    QCOMPARE(repo.visibleDay()->country, QStringLiteral("Canada"));
    QCOMPARE(repo.visibleDay()->kind, QStringLiteral("port"));
    QCOMPARE(repo.identityDays().size(), 3);
    // K-12: the vehicle name is the day's, from segments.vehicle_name.
    QCOMPARE(repo.identityDays().at(2).vehicleName, QStringLiteral("Norwegian Escape"));
    QCOMPARE(repo.trip().dayCount, 17);
    QCOMPARE(repo.snapshot().isLiveDay, true);
    QCOMPARE(repo.snapshot().canGoPrev, true);
    QCOMPARE(repo.snapshot().canGoNext, true);
}

// Brief 10 PR 4, K10. The trip-level chrome the journal line paints comes from
// the repository, so no ViewModel getter branches on "live else fixture".
void TstDayTripRepository::liveRowsCarryTheJournalChromeAndEmptyTheBanner()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, threeDays());

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);

    // The day's own segment names the vehicle (K-12), never the fixture short
    // name (K10, Q1). Before 021 this read trips.ship.
    QCOMPARE(repo.snapshot().visible.shipShortName, QStringLiteral("Norwegian Escape"));
    QCOMPARE(repo.snapshot().visible.dayCount, 17);
    QCOMPARE(repo.snapshot().visible.date, kHalifax);
    QCOMPARE(repo.snapshot().visible.dayKind, QStringLiteral("port"));
    QCOMPARE(repo.snapshot().visible.portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(repo.snapshot().visible.dayNumber, 3);
    // K10: an empty banner is a claim that these rows are not the design file.
    QVERIFY(repo.snapshot().visible.label.isEmpty());

    // The projected day carries the same two values, so a getter reads one row.
    QCOMPARE(repo.visibleDay()->portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(repo.visibleDay()->dayNumber, 3);
}

void TstDayTripRepository::liveRowsWithoutVehicleNameLeaveVehicleNameEmpty()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}"));
    QJsonArray trips;
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, listBody(trips));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(threeDays()));
    TpSegmentScript::scriptNone(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);

    // K-12: without segments, live rows have no vehicle name; never fall back to fixture
    QVERIFY(repo.snapshot().visible.shipShortName.isEmpty());
    QVERIFY(repo.visibleDay()->vehicleName.isEmpty());
}

void TstDayTripRepository::liveRowCarriesShipTimeOffsetAndScope()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, threeDays());

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);

    const DayRow *day = repo.visibleDay();
    QVERIFY(day != nullptr);
    QCOMPARE(day->id, QStringLiteral("day-03"));
    QCOMPARE(day->scope, QStringLiteral("scope-escape"));
    QVERIFY(day->segmentTimeOffsetMin.has_value());
    QCOMPARE(day->segmentTimeOffsetMin.value(), 360);
}

void TstDayTripRepository::liveRowWithoutAServerOffsetLeavesItAbsent()
{
    // Seam 3, rowFrom. C13: offsetFor returns nullopt, never 0. A day the
    // server never gave an offset for is not a UTC day, and Brief 13's
    // "ship clock unknown" rule cannot exist until the two are distinguishable.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, threeDaysNoOffsetOnHalifax());

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);

    const DayRow *day = repo.visibleDay();
    QVERIFY(day != nullptr);
    QCOMPARE(day->id, QStringLiteral("day-03"));
    QVERIFY(!day->segmentTimeOffsetMin.has_value());

    // Boundary: the embark day was given an explicit 0, and that is a genuine
    // UTC offset. It must stay engaged, or the fix has traded one collision
    // for the other.
    const QVector<DayRow> days = repo.days();
    QCOMPARE(days.size(), 3);
    QVERIFY(days.at(0).segmentTimeOffsetMin.has_value());
    QCOMPARE(days.at(0).segmentTimeOffsetMin.value(), 0);
    QVERIFY(!days.at(1).segmentTimeOffsetMin.has_value());
}

void TstDayTripRepository::lastGoodRowsTagTheSourceLastGoodOnAFailedFetch()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401, QByteArrayLiteral("{}"));

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.state(), SyncState::Failed);

    // K5: stale rows stay visible, and the source tag says they are stale.
    QCOMPARE(repo.source(), Source::LastGood);
    QCOMPARE(repo.identityDays().size(), 3);
    QCOMPARE(repo.visibleDay()->portName, QStringLiteral("Halifax"));
}

void TstDayTripRepository::offlineKeepsLastGoodAndReportsOffline()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    FakeArtworkTransport fake;
    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("host unreachable");
    fake.script(QStringLiteral("POST"), kAuthPath, down);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.state(), SyncState::Offline);

    QCOMPARE(repo.source(), Source::LastGood);
    QCOMPARE(repo.identityDays().size(), 3);
    QVERIFY(repo.lastError().code.isEmpty());
}

void TstDayTripRepository::anEmptyLiveListLeavesTheFixture()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, QJsonArray());

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.state(), SyncState::Failed);

    QCOMPARE(repo.source(), Source::Fixture);
    QCOMPARE(repo.identityDays().size(), 0);
    QCOMPARE(repo.visibleDay()->date, kHalifax);
    QCOMPARE(repo.snapshot().visible.label, QStringLiteral("design fixture - not sync"));
}

void TstDayTripRepository::changedFiresWhenTheLiveListLands()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, threeDays());

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    QSignalSpy spy(&repo.notifier(), &TripRepositorySignals::changed);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);
    QVERIFY(spy.count() > 0);
}

void TstDayTripRepository::pagerWalksTheLiveListAndStartsNoRequest()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, threeDays());

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);
    const int settled = fake.calls().size();

    QVERIFY(repo.selectNextDay());
    QCOMPARE(repo.visibleDay()->date, kSydney);
    QCOMPARE(repo.snapshot().canGoNext, false);
    QCOMPARE(repo.snapshot().isLiveDay, false);
    QVERIFY(!repo.selectNextDay());

    QVERIFY(repo.selectPrevDay());
    QCOMPARE(repo.visibleDay()->date, kHalifax);
    QVERIFY(repo.selectPrevDay());
    QCOMPARE(repo.visibleDay()->date, kStart);
    QCOMPARE(repo.snapshot().canGoPrev, false);
    QVERIFY(!repo.selectPrevDay());

    // K25: a swipe is a walk over rows already held. Zero extra requests.
    QCOMPARE(fake.calls().size(), settled);
}

void TstDayTripRepository::selectDateSyncsTheFixtureSoOccasionsFollow()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, threeDays());

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);

    QVERIFY(repo.selectDate(kSydney));
    QCOMPARE(repo.visibleDay()->date, kSydney);
    QCOMPARE(m_trip->data().date, kSydney);
    QVERIFY(!repo.occasions().isEmpty());
    QCOMPARE(repo.occasions().size(), m_trip->data().occasions.size());
    QCOMPARE(repo.occasions().first().name, m_trip->data().occasions.first().name);
}

void TstDayTripRepository::selectDateMissKeepsTheDayAndEmptiesOccasions()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    // A calendar the fixture does not carry, so the fixture sync misses.
    QJsonArray items;
    items.append(dayJson(QStringLiteral("day-99"), QStringLiteral("2027-01-01"),
                         QStringLiteral("port"), QStringLiteral("Lisbon"),
                         QStringLiteral("Portugal")));
    scriptCalendar(fake, items);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);

    QCOMPARE(repo.visibleDay()->date, QDate(2027, 1, 1));
    // K14: never paint another day's events.
    QVERIFY(repo.occasions().isEmpty());
    QCOMPARE(m_trip->data().date, kHalifax);

    // An unknown date is a miss and moves nothing.
    QVERIFY(!repo.selectDate(QDate(2030, 5, 5)));
    QCOMPARE(repo.visibleDay()->date, QDate(2027, 1, 1));
}

void TstDayTripRepository::selectLiveDayReturnsToTheLiveDate()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, threeDays());

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);

    QVERIFY(repo.selectNextDay());
    QCOMPARE(repo.snapshot().isLiveDay, false);
    QVERIFY(repo.selectLiveDay());
    QCOMPARE(repo.visibleDay()->date, kHalifax);
    QCOMPARE(repo.snapshot().isLiveDay, true);
    // Same contract as the fixture: no move, no true, and never a request.
    QVERIFY(!repo.selectLiveDay());
}

void TstDayTripRepository::pagerFallsBackToTheFixtureWhenIdle()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kDayIdentityDescriptor);
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);

    QCOMPARE(repo.source(), Source::Fixture);
    QVERIFY(repo.selectNextDay());
    QCOMPARE(repo.visibleDay()->date, kSydney);
    QVERIFY(repo.selectPrevDay());
    QCOMPARE(repo.visibleDay()->date, kHalifax);
    QVERIFY(repo.selectDate(kStart));
    QCOMPARE(repo.visibleDay()->date, kStart);
    QVERIFY(!repo.selectDate(QDate(2030, 5, 5)));
    QVERIFY(repo.selectLiveDay());
    QCOMPARE(repo.visibleDay()->date, kHalifax);
    QVERIFY(repo.identityDays().isEmpty());
    QVERIFY(repo.trip().id.isEmpty());
    QCOMPARE(fake.calls().size(), 0);
}

void TstDayTripRepository::refreshKeepsTheSelectedDateWhenItSurvives()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, threeDays());

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);

    QVERIFY(repo.selectNextDay());
    QCOMPARE(repo.visibleDay()->date, kSydney);

    repo.refresh();
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 2);
    QCOMPARE(repo.visibleDay()->date, kSydney); // K15
}

void TstDayTripRepository::refreshJumpsToTheLiveDateWhenTheSelectedDayIsGone()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, threeDays());

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);
    QVERIFY(repo.selectPrevDay());
    QCOMPARE(repo.visibleDay()->date, kStart);

    // The next list drops embark day, so the selected date no longer exists.
    QJsonArray without;
    without.append(threeDays().at(1));
    without.append(threeDays().at(2));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(without));
    TpSegmentScript::scriptNone(fake);
    repo.refresh();
    QTRY_COMPARE(repo.identityDays().size(), 2);
    QCOMPARE(repo.visibleDay()->date, kHalifax); // K8 liveDate
}

void TstDayTripRepository::stateMapsTheChannelState_data()
{
    QTest::addColumn<int>("authStatus");
    QTest::addColumn<bool>("deliver");
    QTest::addColumn<int>("expected");

    QTest::newRow("checking") << 200 << false << int(SyncState::Checking);
    QTest::newRow("ready") << 200 << true << int(SyncState::Ready);
    QTest::newRow("offline") << 0 << true << int(SyncState::Offline);
    QTest::newRow("failed") << 401 << true << int(SyncState::Failed);
}

void TstDayTripRepository::stateMapsTheChannelState()
{
    QFETCH(int, authStatus);
    QFETCH(bool, deliver);
    QFETCH(int, expected);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptCalendar(fake, threeDays());
    if (authStatus != 200) {
        ArtworkReply auth;
        auth.status = authStatus;
        auth.body = QByteArrayLiteral("{}");
        auth.error = QStringLiteral("host unreachable");
        fake.script(QStringLiteral("POST"), kAuthPath, auth);
    }

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    if (deliver) {
        fake.deliverAll();
        fake.deliverAll();
        fake.deliverAll();
        fake.deliverAll(); // segment list (K-12)
    }
    QCOMPARE(int(repo.state()), expected);
}

void TstDayTripRepository::lastErrorIsNonemptyOnlyWhenFailed()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401, QByteArrayLiteral("{}"));

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.state(), SyncState::Failed);

    QCOMPARE(repo.lastError().code, QStringLiteral("login failed"));
    QCOMPARE(repo.lastError().subject, QStringLiteral("day-identity"));
    QVERIFY(!repo.asOf().isValid());
}

void TstDayTripRepository::writesAreRefusedAndChecklistFollowsTheFixture()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kDayIdentityDescriptor);
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);

    FieldWrite write;
    write.collection = QStringLiteral("days");
    write.field = QStringLiteral("kind");
    QVERIFY(repo.enqueue(write).isEmpty());
    QVERIFY(repo.pending().isEmpty());
    QCOMPARE(repo.isChecklistMember(), fixture.isChecklistMember());
    QCOMPARE(repo.canEditChecklist(), fixture.canEditChecklist());
}

// TDD 01 Phase 3 step 3.6. With a queue installed, the two stubs above become
// the durable writer's side: a write reaches the disk and pending() reports it.
// K3's "this channel is read-only" was never a property of the repository - it
// was the absence of anywhere to put a write.
void TstDayTripRepository::aWriteReachesTheQueueOnceOneIsInstalled()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kDayIdentityDescriptor);
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);

    const QJsonObject pack = TpSyncPack::shippedSyncPack();
    QVERIFY(!pack.isEmpty());
    const QString synced = TpSyncPack::firstSyncedCollection(pack);
    QVERIFY(!synced.isEmpty());
    const kvp::sync::CollectionRegistry registry = SyncedCollections::fromPack(pack);
    DeviceStore store(dir.path());
    WriteQueue queue(store.records(), registry, QStringLiteral("dev-a"));
    repo.setWriteQueue(&queue);

    QJsonObject row;
    row.insert(QStringLiteral("id"), QStringLiteral("row-1"));
    row.insert(QStringLiteral("rev"), 2);
    row.insert(QStringLiteral("note"), QStringLiteral("before"));
    const QString writeId = repo.enqueue(WriteProject::writeFor(
        synced, row, QStringLiteral("note"), QJsonValue(QStringLiteral("after"))));

    QVERIFY(!writeId.isEmpty());
    const QVector<WriteReceipt> waiting = repo.pending();
    QCOMPARE(waiting.size(), 1);
    QCOMPARE(waiting.at(0).writeId, writeId);
    QCOMPARE(waiting.at(0).state, WriteState::Queued);
}

// The stamp this repository puts on an envelope is `updated_at`, which section
// 6.9 shows the other side as `versions[].at` - the line a person reads beside
// a conflicting value. Nothing observed it, so an empty stamp would have passed
// every case above, and the clock behind it was the one wall clock in the tree
// no test could redirect (`AssetChannel::setClock` is the shape every
// other one already uses).
void TstDayTripRepository::theEnvelopeCarriesTheMomentOfTheEdit()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kDayIdentityDescriptor);
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);

    const QJsonObject pack = TpSyncPack::shippedSyncPack();
    const QString synced = TpSyncPack::firstSyncedCollection(pack);
    QVERIFY(!synced.isEmpty());
    const kvp::sync::CollectionRegistry registry = SyncedCollections::fromPack(pack);
    DeviceStore store(dir.path());
    WriteQueue queue(store.records(), registry, QStringLiteral("dev-a"));
    repo.setWriteQueue(&queue);
    repo.setClock(FixedClock(QDateTime(QDate(2026, 9, 28), QTime(14, 5), QTimeZone::UTC)));

    QJsonObject row;
    row.insert(QStringLiteral("id"), QStringLiteral("row-1"));
    row.insert(QStringLiteral("rev"), 2);
    row.insert(QStringLiteral("note"), QStringLiteral("before"));
    QVERIFY(!repo.enqueue(WriteProject::writeFor(synced, row, QStringLiteral("note"),
                                                 QJsonValue(QStringLiteral("after"))))
                 .isEmpty());

    kvp::sync::OfflineQueue raw(store.records(), registry);
    const auto waiting = raw.pending(synced);
    QVERIFY(waiting.ok());
    QCOMPARE(waiting.value().size(), 1);
    QCOMPARE(waiting.value().at(0).updatedAt, QStringLiteral("2026-09-28T14:05:00.000Z"));
}

void TstDayTripRepository::theRepositoryRefusesWhateverTheQueueRefuses()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kDayIdentityDescriptor);
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);

    const kvp::sync::CollectionRegistry registry =
        SyncedCollections::fromPack(TpSyncPack::shippedSyncPack());
    DeviceStore store(dir.path());
    WriteQueue queue(store.records(), registry, QStringLiteral("dev-a"));
    repo.setWriteQueue(&queue);

    QJsonObject row;
    row.insert(QStringLiteral("id"), QStringLiteral("row-1"));
    row.insert(QStringLiteral("rev"), 2);
    // `days` is a collection the pack decides NOT to sync, so nothing about it
    // may leave this device - the repository adds no second opinion.
    QVERIFY(repo.enqueue(WriteProject::writeFor(QStringLiteral("days"), row,
                                                QStringLiteral("kind"),
                                                QJsonValue(QStringLiteral("port"))))
                .isEmpty());
    QVERIFY(repo.pending().isEmpty());
}

// Brief 10 PR 5. prefetchOtherDays walks ITripRepository::days(). That answer
// is the active calendar as domain rows; identityDays() stays the day-identity
// view of the same list and is empty while the fixture is serving.
void TstDayTripRepository::daysServeTheLiveCalendarAsDomainRows()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, threeDays());

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);

    const QVector<DayRow> days = repo.days();
    QCOMPARE(days.size(), 3);
    QCOMPARE(days.at(1).date, kHalifax);
    QCOMPARE(days.at(1).portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(days.at(1).portName, QStringLiteral("Halifax"));
    QCOMPARE(days.at(1).dayNumber, 3);
    QCOMPARE(days.at(1).segmentTimeOffsetMin.value_or(0), 360);
    QCOMPARE(days.size(), repo.identityDays().size());
}

void TstDayTripRepository::daysFallBackToTheFixtureCalendarWhenIdle()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kDayIdentityDescriptor);
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);

    QCOMPARE(repo.source(), Source::Fixture);
    QCOMPARE(repo.days().size(), fixture.days().size());
    QVERIFY(repo.days().size() > 1);
    QCOMPARE(repo.days().at(2).portName, QStringLiteral("Halifax"));
    QVERIFY(repo.identityDays().isEmpty());
    QCOMPARE(fake.calls().size(), 0);
}

// Brief 12 PR 6 seam 3. rowFrom is the live and last-good path's ONE parse
// site: the HH:MM string the server sent becomes minutes exactly here, and
// every layer above it holds minutes. DayIdentityRow keeps the strings because
// it is the wire and the last-good file.
void TstDayTripRepository::liveRowCarriesTheCallWindowAsMinutes()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, calendarWithHalifaxWindow(QStringLiteral("08:00"),
                                                   QStringLiteral("08:00"),
                                                   QStringLiteral("16:30"), true, 25, 30, 12));

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);

    const DayRow *day = repo.visibleDay();
    QVERIFY(day != nullptr);
    QCOMPARE(day->arrivalMin.value_or(-1), 480);
    QCOMPARE(day->gangwayOpenMin.value_or(-1), 480);
    QCOMPARE(day->allAboardMin.value_or(-1), 990);
    QVERIFY(day->tender);
    QCOMPARE(day->tenderOutMin, 25);
    QCOMPARE(day->tenderBackMin, 30);
    QCOMPARE(day->gangwayQueueMin, 12);

    // The sea day in the same list carries nothing, and a duration's absent
    // value is 0 where a clock's is nullopt.
    const QVector<DayRow> days = repo.days();
    QCOMPARE(days.size(), 3);
    QVERIFY(!days.at(0).arrivalMin.has_value());
    QVERIFY(!days.at(0).gangwayOpenMin.has_value());
    QVERIFY(!days.at(0).allAboardMin.has_value());
    QVERIFY(!days.at(0).tender);
    QCOMPARE(days.at(0).tenderOutMin, 0);
    QCOMPARE(days.at(0).tenderBackMin, 0);
    QCOMPARE(days.at(0).gangwayQueueMin, 0);
}

void TstDayTripRepository::aDroppedClockStaysAbsentAndMidnightStaysEngaged()
{
    // C13's shape one column over. An empty string is "the curator never said"
    // and must not read as 00:00; a genuine 00:00 must not read as absent.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, calendarWithHalifaxWindow(QStringLiteral("00:00"), QString(),
                                                   QStringLiteral("00:00")));

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);

    const DayRow *day = repo.visibleDay();
    QVERIFY(day != nullptr);
    QVERIFY(day->arrivalMin.has_value());
    QCOMPARE(day->arrivalMin.value(), 0);
    QVERIFY(!day->gangwayOpenMin.has_value());
    QVERIFY(day->allAboardMin.has_value());
    QCOMPARE(day->allAboardMin.value(), 0);
}

void TstDayTripRepository::anUnpaddedOrOutOfRangeClockIsAbsent()
{
    // Brief 05 K12 padding, enforced one layer down from the wire. An unusable
    // clock is not half a window - it is no window, and the paint hides.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, calendarWithHalifaxWindow(QStringLiteral("8:00"),
                                                   QStringLiteral("24:00"),
                                                   QStringLiteral("aa:bb")));

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);

    const DayRow *day = repo.visibleDay();
    QVERIFY(day != nullptr);
    QVERIFY(!day->arrivalMin.has_value());
    QVERIFY(!day->gangwayOpenMin.has_value());
    QVERIFY(!day->allAboardMin.has_value());
}

void TstDayTripRepository::aLiveIncompletePortRowKeepsTheFixtureSentenceOffTheRow()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, calendarWithHalifaxWindow(QStringLiteral("08:00"),
                                                   QStringLiteral("08:00"), QString()));

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);

    QVERIFY(!repo.snapshot().visible.ashoreRange.isEmpty());
    QVERIFY(repo.visibleDay()->gangwayOpenMin.has_value());
    QVERIFY(!repo.visibleDay()->allAboardMin.has_value());
}

void TstDayTripRepository::packingWithoutAChannelStaysIdle()
{
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kDayIdentityDescriptor);
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &channel);
    QCOMPARE(repo.packState(), QStringLiteral("idle"));
    QVERIFY(repo.packingPlans().isEmpty());
    QVERIFY(repo.packingItemStates().isEmpty());
    QVERIFY(repo.packingTravelerId().isEmpty());
    QVERIFY(repo.packingWriteMessage().isEmpty());
    repo.setPackingTravelerId(QStringLiteral("t1"));
    repo.setPacked(QStringLiteral("i1"), true);
    repo.refreshPack();
    QCOMPARE(repo.packState(), QStringLiteral("idle"));
}

void TstDayTripRepository::packingRefreshReadsPlansAndEditors()
{
    FakeArtworkTransport fake;
    ArtworkReply auth;
    auth.status = 200;
    QJsonObject rec;
    rec.insert(QStringLiteral("id"), QStringLiteral("u1"));
    QJsonObject authBody;
    authBody.insert(QStringLiteral("token"), QStringLiteral("tok"));
    authBody.insert(QStringLiteral("record"), rec);
    auth.body = QJsonDocument(authBody).toJson(QJsonDocument::Compact);
    fake.script(QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"), auth);

    QJsonObject scope;
    QJsonArray modules;
    modules.append(QStringLiteral("wardrobe"));
    scope.insert(QStringLiteral("enabled_modules"), modules);
    QJsonArray members;
    members.append(QStringLiteral("u1"));
    scope.insert(QStringLiteral("members"), members);
    QJsonArray editors;
    editors.append(QStringLiteral("u1"));
    scope.insert(QStringLiteral("editors"), editors);
    QJsonObject scopesBody;
    QJsonArray scopeItems;
    scopeItems.append(scope);
    scopesBody.insert(QStringLiteral("items"), scopeItems);
    ArtworkReply scopes;
    scopes.status = 200;
    scopes.body = QJsonDocument(scopesBody).toJson(QJsonDocument::Compact);
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                scopes);

    QJsonObject line;
    line.insert(QStringLiteral("item_id"), QStringLiteral("i1"));
    line.insert(QStringLiteral("name"), QStringLiteral("Hat"));
    line.insert(QStringLiteral("decision"), QStringLiteral("include"));
    line.insert(QStringLiteral("reason"), QStringLiteral("Sun."));
    QJsonObject traveler;
    traveler.insert(QStringLiteral("id"), QStringLiteral("t1"));
    QJsonObject user;
    user.insert(QStringLiteral("id"), QStringLiteral("u1"));
    traveler.insert(QStringLiteral("user"), user);
    QJsonObject plan;
    plan.insert(QStringLiteral("id"), QStringLiteral("p1"));
    plan.insert(QStringLiteral("status"), QStringLiteral("active"));
    plan.insert(QStringLiteral("traveler"), traveler);
    QJsonArray lines;
    lines.append(line);
    plan.insert(QStringLiteral("lines"), lines);
    plan.insert(QStringLiteral("leave_out"), QJsonArray());
    plan.insert(QStringLiteral("gaps"), QJsonArray());
    // D-1: per-trip state, on the plan. `items.state` is gone at migration 020.
    QJsonObject itemStates;
    itemStates.insert(QStringLiteral("i1"), QStringLiteral("owned"));
    plan.insert(QStringLiteral("item_states"), itemStates);
    QJsonObject plansBody;
    QJsonArray planItems;
    planItems.append(plan);
    plansBody.insert(QStringLiteral("items"), planItems);
    ArtworkReply plans;
    plans.status = 200;
    plans.body = QJsonDocument(plansBody).toJson(QJsonDocument::Compact);
    fake.script(QStringLiteral("GET"),
                QStringLiteral("/api/collections/packing_plans/records"), plans);

    QJsonArray trips;
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, listBody(trips));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(threeDays()));
    TpSegmentScript::scriptNone(fake);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    AssetChannel identity(fake, kDayIdentityDescriptor);
    configure(identity, dir.path());
    AssetChannel packing(fake, kPackingDescriptor);
    packing.setBaseUrl(kHost);
    packing.setEmail(QStringLiteral("kelby@example.com"));
    packing.setPassword(QStringLiteral("secret"));
    packing.setTripId(QStringLiteral("trip1"));
    packing.setCacheRoot(dir.path());

    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, nullptr, nullptr, &packing);
    const kvp::sync::CollectionRegistry registry =
        SyncedCollections::fromPack(TpSyncPack::shippedSyncPack());
    DeviceStore store(dir.filePath(QStringLiteral("queue")));
    WriteQueue queue(store.records(), registry, QStringLiteral("dev-a"));
    repo.setWriteQueue(&queue);

    QCOMPARE(repo.canEditChecklist(), false);
    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);
    repo.refreshPack();
    QTRY_COMPARE(repo.packState(), QStringLiteral("ready"));
    QCOMPARE(repo.packingPlans().size(), 1);
    QVERIFY(repo.canEditChecklist());
    QVERIFY(repo.isChecklistMember());
    QCOMPARE(repo.packingTravelerId(), QStringLiteral("t1"));
    repo.setPackingTravelerId(QStringLiteral("t1"));
    QCOMPARE(repo.packingItemStates().value(QStringLiteral("i1")).toString(),
             QStringLiteral("owned"));
}

namespace {

/// D-1. A packing server whose plan row carries the 020 column: `item_states`
/// per (trip, traveler), and the `rev` a merge is decided against. No `items`
/// collection is scripted at all, because nothing may ask for one.
void scriptPackingServer(FakeArtworkTransport &fake, const QString &state, int rev)
{
    QJsonObject rec;
    rec.insert(QStringLiteral("id"), QStringLiteral("u1"));
    QJsonObject auth;
    auth.insert(QStringLiteral("token"), QStringLiteral("tok"));
    auth.insert(QStringLiteral("record"), rec);
    scriptReply(fake, QStringLiteral("POST"),
                QStringLiteral("/api/collections/users/auth-with-password"), 200,
                QJsonDocument(auth).toJson(QJsonDocument::Compact));

    QJsonObject scope;
    QJsonArray modules;
    modules.append(QStringLiteral("wardrobe"));
    scope.insert(QStringLiteral("enabled_modules"), modules);
    QJsonArray one;
    one.append(QStringLiteral("u1"));
    scope.insert(QStringLiteral("members"), one);
    scope.insert(QStringLiteral("editors"), one);
    QJsonArray scopeItems;
    scopeItems.append(scope);
    scriptReply(fake, QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                200, listBody(scopeItems));

    QJsonObject line;
    line.insert(QStringLiteral("item_id"), QStringLiteral("i1"));
    line.insert(QStringLiteral("name"), QStringLiteral("Hat"));
    line.insert(QStringLiteral("decision"), QStringLiteral("include"));
    QJsonObject user;
    user.insert(QStringLiteral("id"), QStringLiteral("u1"));
    QJsonObject traveler;
    traveler.insert(QStringLiteral("id"), QStringLiteral("t1"));
    traveler.insert(QStringLiteral("user"), user);
    QJsonArray lines;
    lines.append(line);
    QJsonObject states;
    states.insert(QStringLiteral("i1"), state);
    QJsonObject plan;
    plan.insert(QStringLiteral("id"), QStringLiteral("p1"));
    plan.insert(QStringLiteral("status"), QStringLiteral("active"));
    plan.insert(QStringLiteral("rev"), rev);
    plan.insert(QStringLiteral("traveler"), traveler);
    plan.insert(QStringLiteral("lines"), lines);
    plan.insert(QStringLiteral("leave_out"), QJsonArray());
    plan.insert(QStringLiteral("gaps"), QJsonArray());
    plan.insert(QStringLiteral("item_states"), states);
    QJsonArray planItems;
    planItems.append(plan);
    scriptReply(fake, QStringLiteral("GET"),
                QStringLiteral("/api/collections/packing_plans/records"), 200,
                listBody(planItems));

    QJsonArray trips;
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, listBody(trips));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(threeDays()));
    TpSegmentScript::scriptNone(fake);
}

void pointPacking(AssetChannel &packing, const QString &root)
{
    packing.setBaseUrl(kHost);
    packing.setEmail(QStringLiteral("kelby@example.com"));
    packing.setPassword(QStringLiteral("secret"));
    packing.setTripId(QStringLiteral("trip1"));
    packing.setCacheRoot(root);
}

} // namespace

// D-1. The one client writer in the tree targeted `items.state`, which 020 step
// 1.20 deletes. It goes on the shared offline queue now, as the whole
// `packing_plans.item_states` map, carrying the base and the rev a merge needs.
void TstDayTripRepository::aPackTapQueuesAnItemStatesWriteOnThePlanRow()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptPackingServer(fake, QStringLiteral("owned"), 3);

    AssetChannel identity(fake, kDayIdentityDescriptor);
    configure(identity, dir.path());
    AssetChannel packing(fake, kPackingDescriptor);
    pointPacking(packing, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, nullptr, nullptr, &packing);

    const kvp::sync::CollectionRegistry registry =
        SyncedCollections::fromPack(TpSyncPack::shippedSyncPack());
    DeviceStore store(dir.filePath(QStringLiteral("queue")));
    WriteQueue queue(store.records(), registry, QStringLiteral("dev-a"));
    repo.setWriteQueue(&queue);

    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);
    repo.refreshPack();
    QTRY_COMPARE(repo.packState(), QStringLiteral("ready"));
    QVERIFY(repo.canEditChecklist());

    repo.setPacked(QStringLiteral("i1"), true);

    const QVector<WriteReceipt> waiting = repo.pending();
    QCOMPARE(waiting.size(), 1);
    QCOMPARE(waiting.at(0).writeId, QStringLiteral("packing_plans/p1"));
    QCOMPARE(waiting.at(0).state, WriteState::Queued);
    QCOMPARE(repo.packingItemStates().value(QStringLiteral("i1")).toString(),
             QStringLiteral("packed"));
    QVERIFY(repo.packingWriteMessage().isEmpty());

    // Neither half of the deleted column is touched, ever.
    QCOMPARE(fake.count(QStringLiteral("GET"),
                        QStringLiteral("/api/collections/items/records")),
             0);
    QCOMPARE(fake.count(QStringLiteral("PATCH"),
                        QStringLiteral("/api/collections/items/records/i1")),
             0);
}

// What `m_packPending` was for, done by the thing that is actually durable. The
// hand-rolled list lived in a channel field and died with the process; the
// queue is on DeviceStore, so a refetch cannot paint over a write still waiting.
void TstDayTripRepository::theQueuedStateSurvivesTheServersNextAnswer()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptPackingServer(fake, QStringLiteral("owned"), 3);

    AssetChannel identity(fake, kDayIdentityDescriptor);
    configure(identity, dir.path());
    AssetChannel packing(fake, kPackingDescriptor);
    pointPacking(packing, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, nullptr, nullptr, &packing);

    const kvp::sync::CollectionRegistry registry =
        SyncedCollections::fromPack(TpSyncPack::shippedSyncPack());
    DeviceStore store(dir.filePath(QStringLiteral("queue")));
    WriteQueue queue(store.records(), registry, QStringLiteral("dev-a"));
    repo.setWriteQueue(&queue);

    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);
    repo.refreshPack();
    QTRY_COMPARE(repo.packState(), QStringLiteral("ready"));
    repo.setPacked(QStringLiteral("i1"), true);
    QCOMPARE(repo.packingItemStates().value(QStringLiteral("i1")).toString(),
             QStringLiteral("packed"));

    // The server has not seen the write - nothing carries one yet - so it keeps
    // answering `owned`. The screen must not un-tick.
    repo.refreshPack();
    QTRY_COMPARE(repo.packState(), QStringLiteral("ready"));
    QCOMPARE(repo.packingItemStates().value(QStringLiteral("i1")).toString(),
             QStringLiteral("packed"));
    QCOMPARE(repo.pending().size(), 1);
}

// Brief 10 K3's answer, one screen over: with nowhere to put a write, the pack
// is read-only rather than a tap that goes nowhere and says nothing.
void TstDayTripRepository::withNoWriteQueueThePackIsReadOnly()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptPackingServer(fake, QStringLiteral("owned"), 3);

    AssetChannel identity(fake, kDayIdentityDescriptor);
    configure(identity, dir.path());
    AssetChannel packing(fake, kPackingDescriptor);
    pointPacking(packing, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, nullptr, nullptr, &packing);

    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);
    repo.refreshPack();
    QTRY_COMPARE(repo.packState(), QStringLiteral("ready"));

    QVERIFY(repo.isChecklistMember());
    QVERIFY(!repo.canEditChecklist());
    repo.setPacked(QStringLiteral("i1"), true);
    QCOMPARE(repo.packingItemStates().value(QStringLiteral("i1")).toString(),
             QStringLiteral("owned"));
    QVERIFY(repo.pending().isEmpty());
}

namespace {

/// The push route's answer for the one plan row: the whole map applied.
void scriptPushAccepts(FakeArtworkTransport &fake)
{
    QJsonObject result;
    result.insert(QStringLiteral("uuid"), QStringLiteral("p1"));
    result.insert(QStringLiteral("outcome"), QStringLiteral("sequential"));
    QJsonArray applied;
    applied.append(QStringLiteral("item_states"));
    result.insert(QStringLiteral("applied"), applied);
    QJsonArray results;
    results.append(result);
    QJsonObject body;
    body.insert(QStringLiteral("collection"), QStringLiteral("packing_plans"));
    body.insert(QStringLiteral("results"), results);
    scriptReply(fake, QStringLiteral("POST"), QStringLiteral("/api/tp/sync/push"), 200,
                QJsonDocument(body).toJson(QJsonDocument::Compact));
}

} // namespace

// I-2. The whole path, end to end: a tap becomes an envelope on this device's
// disk, the envelope reaches the merge route, and the server's answer settles
// it. Before this the write reached the disk and stopped there.
void TstDayTripRepository::aPackTapReachesTheServerAndSettles()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptPackingServer(fake, QStringLiteral("owned"), 3);
    scriptPushAccepts(fake);

    AssetChannel identity(fake, kDayIdentityDescriptor);
    configure(identity, dir.path());
    AssetChannel packing(fake, kPackingDescriptor);
    pointPacking(packing, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, nullptr, nullptr, &packing);

    const kvp::sync::CollectionRegistry registry =
        SyncedCollections::fromPack(TpSyncPack::shippedSyncPack());
    DeviceStore store(dir.filePath(QStringLiteral("queue")));
    WriteQueue queue(store.records(), registry, QStringLiteral("dev-a"));
    repo.setWriteQueue(&queue);
    // The bearer is the packing channel's own token (Brief 17 K4: packing is a
    // separate identity), asked for at send time rather than copied.
    SyncPushChannel push(fake, [&packing] { return packing.token(); });
    push.setBaseUrl(kHost);
    push.setQueue(&queue);
    repo.setWritePush(&push);

    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);
    repo.refreshPack();
    QTRY_COMPARE(repo.packState(), QStringLiteral("ready"));
    QVERIFY(repo.canEditChecklist());

    // A server that took the write answers its next list with the new value and
    // the rev it bumped to. Scripted now, so the re-list the settle triggers
    // reads what a real server would say rather than the row the tap replaced.
    scriptPackingServer(fake, QStringLiteral("packed"), 4);

    repo.setPacked(QStringLiteral("i1"), true);

    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/tp/sync/push")), 1);
    QTRY_VERIFY(repo.pending().isEmpty());
    // The tick stays on after the save, and it is now the SERVER's answer
    // rather than this device's overlay. A settle that did not re-list would
    // paint `owned` here - the value the write replaced - and the next tap
    // would push a rev the server had already moved past.
    QTRY_COMPARE(repo.packingItemStates().value(QStringLiteral("i1")).toString(),
                 QStringLiteral("packed"));
}

// Mid-Atlantic and back. The send fails, the tick stays on the screen because
// the envelope is still this device's, and the next time Pack is opened - the
// one moment the app knows it has a server again - it goes out.
void TstDayTripRepository::aTapMadeOfflineGoesOutOnTheNextRefresh()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptPackingServer(fake, QStringLiteral("owned"), 3);
    ArtworkReply offline;
    offline.status = 0;
    offline.error = QStringLiteral("host unreachable");
    fake.scriptOnce(QStringLiteral("POST"), QStringLiteral("/api/tp/sync/push"), offline);
    scriptPushAccepts(fake);

    AssetChannel identity(fake, kDayIdentityDescriptor);
    configure(identity, dir.path());
    AssetChannel packing(fake, kPackingDescriptor);
    pointPacking(packing, dir.path());
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, nullptr, nullptr, &packing);

    const kvp::sync::CollectionRegistry registry =
        SyncedCollections::fromPack(TpSyncPack::shippedSyncPack());
    DeviceStore store(dir.filePath(QStringLiteral("queue")));
    WriteQueue queue(store.records(), registry, QStringLiteral("dev-a"));
    repo.setWriteQueue(&queue);
    SyncPushChannel push(fake, [&packing] { return packing.token(); });
    push.setBaseUrl(kHost);
    push.setQueue(&queue);
    repo.setWritePush(&push);

    (void)repo.snapshot();
    QTRY_COMPARE(repo.source(), Source::Live);
    repo.refreshPack();
    QTRY_COMPARE(repo.packState(), QStringLiteral("ready"));

    repo.setPacked(QStringLiteral("i1"), true);
    QTRY_COMPARE(repo.pending().size(), 1);
    QCOMPARE(repo.pending().at(0).state, WriteState::Queued);
    QCOMPARE(repo.packingItemStates().value(QStringLiteral("i1")).toString(),
             QStringLiteral("packed"));

    repo.refreshPack();
    QTRY_VERIFY(repo.pending().isEmpty());
    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/tp/sync/push")), 2);
}

QTEST_MAIN(TstDayTripRepository)
#include "tst_day_trip_repository.moc"
