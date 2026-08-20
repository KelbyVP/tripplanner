// DayTripRepository: async days fail-closed, segments best-effort. Fake transport.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrlQuery>

#include "DayIdentityCache.h"
#include "DayIdentityProject.h"
#include "DayTripRepository.h"
#include "FakeArtworkTransport.h"
#include "FakeTripRepository.h"
#include "FixtureRepository.h"
#include "FixtureTrip.h"

class TstDayTripRepository : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void ensureReturnsBeforeFakeDeliversReadyHalifax();
    void segmentTimeOffsetMinReachesCacheAndRow();
    void vehicleNameFromSegmentsReachesJournalToken();
    void tripIdHitsRecordThenListsDaysThenSegments();
    void reservationMatchAmongTwoTrips();
    void emptyUrlOrPasswordIsIdleNoHttpNoCacheRead();
    void statusZeroAfterLastGoodIsOfflineOverlayKept();
    void twoDayPagesConcatenateAndSecondGetIsPage2();
    void readyReadIssuesZeroExtraHttp();
    void secondRefreshWhileInFlightDrops();
    void selectedDateStillPresentAfterRefreshIsKept();
    void selectedDateGoneAfterRefreshJumpsToLiveDate();
    void auth401IsFailedLastGoodKept();
    void tripId404Or403OrEmptyRecordFailsWithNoDaysGet();
    void zeroTripsOrManyWithoutReservationFails();
    void emptyDays200DoesNotOverwriteLastGood();
    void emptySegments200StillPersistsDaysReadyEmptyVehicle();
    void segmentsStatusZeroStillPersistsDaysReadyEmptyVehicle();
    void segments4xxStillPersistsDaysReadyEmptyVehicle();
    void segmentsMalformedJsonStillPersistsDaysReadyEmptyVehicle();
    void idleIgnoresFileOnDisk();
    void productionMissPathTypeIsFixtureRepository();
    void enqueueAndChecklistForwardToMissPath();
    void daysStatusZeroIsOfflineNoSegments();
    void days4xxDoesNotOverwriteLastGood();
    void overlayPagerAndMissSelectDate();
    void emptyEmailUsesDefaultIdentity();
    void nullMissPathAndNullCacheStillSafe();
    void emptyAuthTokenIsFailed();
    void tripList4xxIsFailed();
    void reservationMissIsFailed();
    void daysMalformedJsonIsFailed();
    void tripIdStatusZeroIsOfflineNoDaysGet();
    void tripListStatusZeroIsOfflineNoDaysGet();
};

namespace {

const QString kHost = QStringLiteral("http://day-identity.test");
const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kTripsPath = QStringLiteral("/api/collections/trips/records");
const QString kTripRecordPath =
    QStringLiteral("/api/collections/trips/records/trip_escape");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");
const QString kSegsPath = QStringLiteral("/api/collections/segments/records");
const QString kOccasionsPath = QStringLiteral("/api/collections/occasions/records");

void scriptReply(FakeArtworkTransport &fake, const QString &method, const QString &path,
                 int status, const QByteArray &body)
{
    ArtworkReply reply;
    reply.status = status;
    reply.body = body;
    fake.script(method, path, reply);
}

void scriptOnce(FakeArtworkTransport &fake, const QString &method, const QString &path,
                int status, const QByteArray &body)
{
    ArtworkReply reply;
    reply.status = status;
    reply.body = body;
    fake.scriptOnce(method, path, reply);
}

void scriptAuthOk(FakeArtworkTransport &fake)
{
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}"));
}

QJsonObject escapeTripJson()
{
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip_escape"));
    trip.insert(QStringLiteral("name"),
                QStringLiteral("Norwegian Escape - New York to Barcelona"));
    trip.insert(QStringLiteral("reservation"), QStringLiteral("65851725"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    trip.insert(QStringLiteral("end"), QStringLiteral("2026-10-12"));
    return trip;
}

QJsonObject dayJson(const QString &date, const QString &kind, const QString &place,
                    const QString &country, int offset)
{
    QJsonObject day;
    day.insert(QStringLiteral("id"), QStringLiteral("day_") + date);
    day.insert(QStringLiteral("date"), date);
    day.insert(QStringLiteral("kind"), kind);
    day.insert(QStringLiteral("place_name"), place);
    day.insert(QStringLiteral("country"), country);
    day.insert(QStringLiteral("scope"), QStringLiteral("scope_escape"));
    day.insert(QStringLiteral("segment_time_offset_min"), offset);
    return day;
}

QJsonObject halifaxDay()
{
    return dayJson(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                   QStringLiteral("Halifax"), QStringLiteral("Canada"), -180);
}

QJsonObject sydneyDay()
{
    return dayJson(QStringLiteral("2026-09-29"), QStringLiteral("port"),
                   QStringLiteral("Sydney NS"), QStringLiteral("Canada"), 0);
}

QByteArray listBody(const QJsonArray &items, int page, int totalPages)
{
    QJsonObject root;
    root.insert(QStringLiteral("page"), page);
    root.insert(QStringLiteral("perPage"), 50);
    root.insert(QStringLiteral("totalItems"), items.size());
    root.insert(QStringLiteral("totalPages"), totalPages);
    root.insert(QStringLiteral("items"), items);
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

QByteArray tripListBody(const QJsonArray &items)
{
    return listBody(items, 1, 1);
}

QByteArray oneTripList()
{
    QJsonArray items;
    items.append(escapeTripJson());
    return tripListBody(items);
}

QByteArray halifaxDaysBody()
{
    QJsonArray items;
    items.append(halifaxDay());
    return listBody(items, 1, 0);
}

QByteArray twoDaysBody()
{
    QJsonArray items;
    items.append(halifaxDay());
    items.append(sydneyDay());
    return listBody(items, 1, 1);
}

QByteArray segmentsBody()
{
    QJsonArray items;
    QJsonObject seg;
    seg.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    seg.insert(QStringLiteral("vehicle_name"), QStringLiteral("Norwegian Escape"));
    items.append(seg);
    return listBody(items, 1, 1);
}

QByteArray emptyListBody()
{
    return listBody(QJsonArray(), 1, 1);
}

void scriptHappyList(FakeArtworkTransport &fake)
{
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, halifaxDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, emptyListBody());
}

void seedMiss(FakeTripRepository &miss)
{
    DayRow row;
    row.date = QDate(2026, 9, 28);
    row.portTitle = QStringLiteral("Halifax, Canada");
    row.shipShortName = QStringLiteral("Escape");
    row.dayNumber = 3;
    row.dayCount = 17;
    row.liveDate = QDate(2026, 9, 28);
    row.label = QStringLiteral("look lock banner");
    miss.setVisibleDay(row);
}

void configure(DayTripRepository &repo)
{
    repo.setBaseUrl(kHost);
    repo.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    repo.setPassword(QStringLiteral("secret"));
}

void drain(FakeArtworkTransport &fake)
{
    for (int i = 0; i < 24; ++i) {
        const int n = fake.calls().size();
        fake.deliverAll();
        if (fake.calls().size() == n)
            return;
    }
}

bool writeLastGood(DayIdentityCache &cache)
{
    QJsonArray days;
    days.append(halifaxDay());
    QJsonArray segs;
    QJsonObject seg;
    seg.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    seg.insert(QStringLiteral("vehicle_name"), QStringLiteral("Norwegian Escape"));
    segs.append(seg);
    return cache.write(projectSnapshot(escapeTripJson(), days, segs, QDate(2026, 9, 28)));
}

const ArtworkCall *nthGet(const FakeArtworkTransport &fake, const QString &path, int which)
{
    int seen = 0;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method != QLatin1String("GET") || call.url.path() != path)
            continue;
        if (seen == which)
            return &call;
        ++seen;
    }
    return nullptr;
}

bool hasPath(const FakeArtworkTransport &fake, const QString &method, const QString &path)
{
    return fake.count(method, path) > 0;
}

} // namespace

void TstDayTripRepository::initTestCase()
{
    qRegisterMetaType<ArtworkReply>();
}

void TstDayTripRepository::ensureReturnsBeforeFakeDeliversReadyHalifax()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);

    QSignalSpy spy(fake.transportSignals(), &AssetTransportSignals::finished);
    configure(repo);
    repo.setEmail(QString());
    repo.setLiveDateOverride(QStringLiteral("2026-09-28"));
    repo.refresh();
    QCOMPARE(spy.count(), 0);
    QCOMPARE(repo.state(), SyncState::Checking);
    drain(fake);
    QCOMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(repo.source(), Source::Live);
    QVERIFY(repo.visibleDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
    QCOMPARE(repo.visibleDay()->portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(repo.visibleDay()->placeName, QStringLiteral("Halifax"));
    QVERIFY(repo.visibleDay()->label.isEmpty());
    QVERIFY(repo.snapshot().header.label.isEmpty());
}

void TstDayTripRepository::segmentTimeOffsetMinReachesCacheAndRow()
{
    FakeArtworkTransport fake;
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(repo.visibleDay()->segmentTimeOffsetMin, -180);
    DayIdentitySnapshot read;
    QVERIFY(cache.read(&read));
    QCOMPARE(read.days.at(0).segmentTimeOffsetMin, -180);
}

void TstDayTripRepository::vehicleNameFromSegmentsReachesJournalToken()
{
    FakeArtworkTransport fake;
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(repo.snapshot().header.vehicleName, QStringLiteral("Norwegian Escape"));
    QCOMPARE(repo.visibleDay()->vehicleName, QStringLiteral("Norwegian Escape"));
}

void TstDayTripRepository::tripIdHitsRecordThenListsDaysThenSegments()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripRecordPath, 200,
                QJsonDocument(escapeTripJson()).toJson(QJsonDocument::Compact));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, halifaxDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.setTripId(QStringLiteral("trip_escape"));
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QVERIFY(hasPath(fake, QStringLiteral("GET"), kTripRecordPath));
    QCOMPARE(fake.count(QStringLiteral("GET"), kTripsPath), 0);
    QVERIFY(hasPath(fake, QStringLiteral("GET"), kDaysPath));
    QVERIFY(hasPath(fake, QStringLiteral("GET"), kSegsPath));
    QCOMPARE(fake.calls().at(0).method, QStringLiteral("POST"));
    QCOMPARE(fake.calls().at(0).url.path(), kAuthPath);
}

void TstDayTripRepository::reservationMatchAmongTwoTrips()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    QJsonObject other = escapeTripJson();
    other.insert(QStringLiteral("id"), QStringLiteral("trip_other"));
    other.insert(QStringLiteral("reservation"), QStringLiteral("00000000"));
    QJsonArray items;
    items.append(other);
    items.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, tripListBody(items));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, halifaxDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.setReservation(QStringLiteral("65851725"));
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    const ArtworkCall *days = nthGet(fake, kDaysPath, 0);
    QVERIFY(days);
    const QString filter = QUrlQuery(days->url).queryItemValue(QStringLiteral("filter"));
    QVERIFY(filter.contains(QStringLiteral("trip_escape")));
    QVERIFY(!filter.contains(QStringLiteral("trip_other")));
}

void TstDayTripRepository::emptyUrlOrPasswordIsIdleNoHttpNoCacheRead()
{
    FakeArtworkTransport fake;
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    QVERIFY(writeLastGood(cache));
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    repo.setPassword(QStringLiteral("secret"));
    repo.refresh();
    QCOMPARE(repo.state(), SyncState::Idle);
    QCOMPARE(repo.source(), Source::Fixture);
    QCOMPARE(fake.calls().size(), 0);
    QCOMPARE(repo.visibleDay()->shipShortName, QStringLiteral("Escape"));
    QVERIFY(repo.selectDate(QDate(2026, 9, 28)));
    QVERIFY(repo.selectLiveDay());
    QVERIFY(!repo.selectNextDay());

    repo.setPassword(QString());
    repo.setBaseUrl(kHost);
    repo.refresh();
    QCOMPARE(repo.state(), SyncState::Idle);
    QCOMPARE(fake.calls().size(), 0);
}

void TstDayTripRepository::statusZeroAfterLastGoodIsOfflineOverlayKept()
{
    FakeArtworkTransport fake;
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    QVERIFY(writeLastGood(cache));
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Offline);
    QCOMPARE(repo.source(), Source::LastGood);
    QVERIFY(repo.visibleDay());
    QCOMPARE(repo.visibleDay()->portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(repo.visibleDay()->placeName, QStringLiteral("Halifax"));
}

void TstDayTripRepository::twoDayPagesConcatenateAndSecondGetIsPage2()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    QJsonArray page1;
    page1.append(halifaxDay());
    QJsonArray page2;
    page2.append(sydneyDay());
    scriptOnce(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(page1, 1, 2));
    scriptOnce(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(page2, 2, 2));
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(repo.snapshot().days.size(), 2);
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 2);
    const ArtworkCall *second = nthGet(fake, kDaysPath, 1);
    QVERIFY(second);
    const QUrlQuery q(second->url);
    QCOMPARE(q.queryItemValue(QStringLiteral("page")), QStringLiteral("2"));
    QCOMPARE(q.queryItemValue(QStringLiteral("perPage")), QStringLiteral("50"));
    QCOMPARE(q.queryItemValue(QStringLiteral("sort")), QStringLiteral("+date"));
    const ArtworkCall *first = nthGet(fake, kDaysPath, 0);
    QVERIFY(first);
    const QUrlQuery q1(first->url);
    QCOMPARE(q.queryItemValue(QStringLiteral("filter")),
             q1.queryItemValue(QStringLiteral("filter")));
    QVERIFY(!q.hasQueryItem(QStringLiteral("offset")));
    QVERIFY(!q1.hasQueryItem(QStringLiteral("offset")));
}

void TstDayTripRepository::readyReadIssuesZeroExtraHttp()
{
    FakeArtworkTransport fake;
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    const int n = fake.calls().size();
    repo.snapshot();
    repo.visibleDay();
    repo.occasions();
    repo.selectDate(QDate(2026, 9, 28));
    repo.selectLiveDay();
    QCOMPARE(fake.calls().size(), n);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
}

void TstDayTripRepository::secondRefreshWhileInFlightDrops()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    const int n = fake.calls().size();
    QVERIFY(n >= 1);
    repo.refresh();
    QCOMPARE(fake.calls().size(), n);
    drain(fake);
    QCOMPARE(repo.state(), SyncState::Ready);
}

void TstDayTripRepository::selectedDateStillPresentAfterRefreshIsKept()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, twoDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.selectDate(QDate(2026, 9, 29)));
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 29));
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 29));
}

void TstDayTripRepository::selectedDateGoneAfterRefreshJumpsToLiveDate()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptOnce(fake, QStringLiteral("GET"), kDaysPath, 200, twoDaysBody());
    scriptOnce(fake, QStringLiteral("GET"), kDaysPath, 200, halifaxDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.selectDate(QDate(2026, 9, 29)));
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
}

void TstDayTripRepository::auth401IsFailedLastGoodKept()
{
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401,
                QByteArrayLiteral("{\"message\":\"invalid\"}"));
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    QVERIFY(writeLastGood(cache));
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Failed);
    QCOMPARE(repo.source(), Source::LastGood);
    QCOMPARE(repo.visibleDay()->placeName, QStringLiteral("Halifax"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstDayTripRepository::tripId404Or403OrEmptyRecordFailsWithNoDaysGet()
{
    const int statuses[] = {404, 403, 200};
    const QByteArray bodies[] = {QByteArrayLiteral("{}"), QByteArrayLiteral("{}"),
                                 QByteArrayLiteral("{}")};
    for (int i = 0; i < 3; ++i) {
        FakeArtworkTransport fake;
        scriptAuthOk(fake);
        scriptReply(fake, QStringLiteral("GET"), kTripRecordPath, statuses[i], bodies[i]);
        FakeTripRepository miss;
        seedMiss(miss);
        TripRepositorySignals sigs;
        QTemporaryDir tmp;
        DayIdentityCache cache(tmp.path());
        DayTripRepository repo(fake, &miss, &sigs, &cache);
        configure(repo);
        repo.setTripId(QStringLiteral("trip_escape"));
        repo.refresh();
        QTRY_COMPARE(repo.state(), SyncState::Failed);
        QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
        QCOMPARE(fake.count(QStringLiteral("GET"), kSegsPath), 0);
    }
}

void TstDayTripRepository::zeroTripsOrManyWithoutReservationFails()
{
    {
        FakeArtworkTransport fake;
        scriptAuthOk(fake);
        scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, emptyListBody());
        FakeTripRepository miss;
        seedMiss(miss);
        TripRepositorySignals sigs;
        QTemporaryDir tmp;
        DayIdentityCache cache(tmp.path());
        DayTripRepository repo(fake, &miss, &sigs, &cache);
        configure(repo);
        repo.refresh();
        QTRY_COMPARE(repo.state(), SyncState::Failed);
        QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
    }
    {
        FakeArtworkTransport fake;
        scriptAuthOk(fake);
        QJsonObject a = escapeTripJson();
        QJsonObject b = escapeTripJson();
        b.insert(QStringLiteral("id"), QStringLiteral("trip_other"));
        b.insert(QStringLiteral("reservation"), QStringLiteral("111"));
        QJsonArray items;
        items.append(a);
        items.append(b);
        scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, tripListBody(items));
        FakeTripRepository miss;
        seedMiss(miss);
        TripRepositorySignals sigs;
        QTemporaryDir tmp;
        DayIdentityCache cache(tmp.path());
        DayTripRepository repo(fake, &miss, &sigs, &cache);
        configure(repo);
        repo.refresh();
        QTRY_COMPARE(repo.state(), SyncState::Failed);
        QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
    }
}

void TstDayTripRepository::emptyDays200DoesNotOverwriteLastGood()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, emptyListBody());
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    QVERIFY(writeLastGood(cache));
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Failed);
    QCOMPARE(repo.source(), Source::LastGood);
    QCOMPARE(repo.visibleDay()->placeName, QStringLiteral("Halifax"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kSegsPath), 0);
    DayIdentitySnapshot read;
    QVERIFY(cache.read(&read));
    QCOMPARE(read.days.at(0).placeName, QStringLiteral("Halifax"));
}

void TstDayTripRepository::emptySegments200StillPersistsDaysReadyEmptyVehicle()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, halifaxDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, emptyListBody());
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(repo.source(), Source::Live);
    QVERIFY(repo.snapshot().header.vehicleName.isEmpty());
    DayIdentitySnapshot read;
    QVERIFY(cache.read(&read));
    QCOMPARE(read.days.size(), 1);
    QVERIFY(read.trip.vehicleName.isEmpty());
}

void TstDayTripRepository::segmentsStatusZeroStillPersistsDaysReadyEmptyVehicle()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, halifaxDaysBody());
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.snapshot().header.vehicleName.isEmpty());
    DayIdentitySnapshot read;
    QVERIFY(cache.read(&read));
    QCOMPARE(read.days.size(), 1);
}

void TstDayTripRepository::segments4xxStillPersistsDaysReadyEmptyVehicle()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, halifaxDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 403,
                QByteArrayLiteral("{\"message\":\"forbidden\"}"));
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.snapshot().header.vehicleName.isEmpty());
    DayIdentitySnapshot read;
    QVERIFY(cache.read(&read));
    QCOMPARE(read.days.at(0).placeName, QStringLiteral("Halifax"));
}

void TstDayTripRepository::segmentsMalformedJsonStillPersistsDaysReadyEmptyVehicle()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, halifaxDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, QByteArrayLiteral("not-json{{{"));
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.snapshot().header.vehicleName.isEmpty());
    DayIdentitySnapshot read;
    QVERIFY(cache.read(&read));
    QCOMPARE(read.days.size(), 1);
}

void TstDayTripRepository::idleIgnoresFileOnDisk()
{
    FakeArtworkTransport fake;
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    QVERIFY(writeLastGood(cache));
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    repo.refresh();
    QCOMPARE(repo.state(), SyncState::Idle);
    QCOMPARE(repo.source(), Source::Fixture);
    QCOMPARE(repo.visibleDay()->shipShortName, QStringLiteral("Escape"));
    QVERIFY(!repo.visibleDay()->label.isEmpty());
    QCOMPARE(fake.calls().size(), 0);
}

void TstDayTripRepository::productionMissPathTypeIsFixtureRepository()
{
    // Session (PR 3) passes FixtureRepository::instance(); tests may inject a fake.
    FakeArtworkTransport fake;
    FixtureTrip trip(nullptr);
    QVERIFY(trip.load(QStringLiteral(TP_FIXTURE_JSON)));
    TripRepositorySignals fixtureSignals;
    FixtureRepository fixture(&trip, &fixtureSignals);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &fixture, &sigs, &cache);
    QCOMPARE(repo.source(), Source::Fixture);
    QCOMPARE(repo.state(), SyncState::Idle);
    QVERIFY(repo.visibleDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
}

void TstDayTripRepository::enqueueAndChecklistForwardToMissPath()
{
    FakeArtworkTransport fake;
    FakeTripRepository miss;
    seedMiss(miss);
    miss.setChecklist(true, false);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    QVERIFY(repo.isChecklistMember());
    QVERIFY(!repo.canEditChecklist());
    FieldWrite write;
    write.collection = QStringLiteral("days");
    write.field = QStringLiteral("note");
    const QString id = repo.enqueue(write);
    QVERIFY(!id.isEmpty());
    QCOMPARE(miss.enqueued.size(), 1);
    QCOMPARE(repo.pending().size(), 1);
}

void TstDayTripRepository::daysStatusZeroIsOfflineNoSegments()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    QVERIFY(writeLastGood(cache));
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Offline);
    QCOMPARE(repo.source(), Source::LastGood);
    QCOMPARE(fake.count(QStringLiteral("GET"), kSegsPath), 0);
}

void TstDayTripRepository::days4xxDoesNotOverwriteLastGood()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 500,
                QByteArrayLiteral("{\"message\":\"boom\"}"));
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    QVERIFY(writeLastGood(cache));
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Failed);
    QCOMPARE(repo.source(), Source::LastGood);
    QCOMPARE(fake.count(QStringLiteral("GET"), kSegsPath), 0);
    DayIdentitySnapshot read;
    QVERIFY(cache.read(&read));
    QCOMPARE(read.days.at(0).placeName, QStringLiteral("Halifax"));
}

void TstDayTripRepository::overlayPagerAndMissSelectDate()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, twoDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.selectNextDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 29));
    QVERIFY(!repo.selectNextDay());
    QVERIFY(repo.selectPrevDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
    QVERIFY(!repo.selectPrevDay());
    QVERIFY(repo.selectDate(QDate(2026, 9, 28)));
    QVERIFY(!repo.selectDate(QDate(2026, 10, 1)));
    QVERIFY(repo.selectLiveDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
}

void TstDayTripRepository::emptyEmailUsesDefaultIdentity()
{
    FakeArtworkTransport fake;
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    repo.setBaseUrl(kHost);
    repo.setPassword(QStringLiteral("secret"));
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QVERIFY(fake.calls().at(0).json.contains("artwork-client@tripplanner.local"));
}

void TstDayTripRepository::nullMissPathAndNullCacheStillSafe()
{
    FakeArtworkTransport fake;
    scriptHappyList(fake);
    TripRepositorySignals sigs;
    DayTripRepository repo(fake, nullptr, &sigs, nullptr);
    QCOMPARE(repo.occasions().size(), 0);
    QCOMPARE(repo.pending().size(), 0);
    QVERIFY(repo.enqueue({}).isEmpty());
    QVERIFY(!repo.selectDate(QDate(2026, 9, 28)));
    QVERIFY(!repo.selectPrevDay());
    QVERIFY(!repo.selectNextDay());
    QVERIFY(!repo.selectLiveDay());
    QVERIFY(!repo.isChecklistMember());
    QVERIFY(!repo.canEditChecklist());
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.visibleDay());
}

void TstDayTripRepository::emptyAuthTokenIsFailed()
{
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"\",\"record\":{}}"));
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Failed);
}

void TstDayTripRepository::tripList4xxIsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 500, QByteArrayLiteral("{}"));
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Failed);
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstDayTripRepository::reservationMissIsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.setReservation(QStringLiteral("no-such"));
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Failed);
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstDayTripRepository::daysMalformedJsonIsFailed()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, QByteArrayLiteral("not-json"));
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Failed);
    QCOMPARE(fake.count(QStringLiteral("GET"), kSegsPath), 0);
}

void TstDayTripRepository::tripIdStatusZeroIsOfflineNoDaysGet()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.setTripId(QStringLiteral("trip_escape"));
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Offline);
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
    QCOMPARE(fake.count(QStringLiteral("GET"), kSegsPath), 0);
}

void TstDayTripRepository::tripListStatusZeroIsOfflineNoDaysGet()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    FakeTripRepository miss;
    seedMiss(miss);
    TripRepositorySignals sigs;
    QTemporaryDir tmp;
    DayIdentityCache cache(tmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &cache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Offline);
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

QTEST_MAIN(TstDayTripRepository)
#include "tst_day_trip_repository.moc"
