// Occasion overlay on DayTripRepository. Fake transport. No :8091.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUrlQuery>

#include "ArtworkPipelineLog.h"
#include "DayIdentityCache.h"
#include "DayIdentityProject.h"
#include "DayTripRepository.h"
#include "FakeArtworkTransport.h"
#include "FakeTripRepository.h"
#include "OccasionCache.h"

class TstOccasionRepository : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void emptyUrlPaintsMissPathAndIssuesNoOccasionGet();
    void leftoverCachePlusEmptyUrlStillFixtureFive();
    void nullVisibleDayIsEmptyNoGet();
    void refreshReturnsBeforeFakeDelivers();
    void list200WithSixItemsMapsPersistsAndMarksReturnCritical();
    void empty200WithLastGoodClearsDateNotFixtureFive();
    void empty200WithoutLastGoodIsEmpty();
    void list500WithLastGoodKeepsRowsAndCalendarReady();
    void statusZeroWithLastGoodKeepsRowsAndCalendarReady();
    void emptyDayIdIssuesNoOccasionRequest();
    void filterQuotesQuoteInDayId();
    void visibleDateMismatchWithoutOverlayIsEmptyNotHalifax();
    void statusZeroDoesNotPersistEmptyArray();
    void nullOccasionCacheStillMapsInMemory();
    void inFlightCoalesceSameDateAddsZeroGets();
    void lastGoodResolvedStillRelistsVisibleOnCompleteLive();
    void mapperVersionOtherThanOneStillRemaps();
    void idleAfterConfiguredReturnsFixtureAndStopsGets();
    void pagerUnresolvedDateStartsGetResolvedDoesNot();
    void prefetchWritesOtherDatesDoesNotChangeVisibleRows();
    void prefetchDoesNotStartOnCompleteLive();
    void prefetchSkipsEmptyIds();
    void prefetchSkipsResolvedDates();
    void prefetchSkipsInFlightDates();
    void prefetchFailureSkipsThatDate();
    void refreshBefore60sIssuesNoSecondVisibleGet();
    void refreshAfterIntervalIssuesSecondVisibleGet();
    void timerTickWhileInFlightAddsZeroGets();
    void idleStopsOccasionTimer();
    void dayFlipToPrefetchedSeaPaintsSeedWithoutNewGet();
    void visibleOccasionReplyWritesPipelineLog();
    void nullSignalsSkipsTimer();
    void intervalZeroStopsTimer();
    void timerTickWithEmptyDayIdAddsZeroGets();
    void timerTickAfterClearedUrlAddsZeroGets();
    void timerSameItemsDoesNotEmitChanged();
    void visibleFailureStillPrefetchesOtherDates();
    void prefetchCapsAtSeventeenOtherDays();
    void idleWithoutMissPathLogsEmpty();
};

namespace {

const QString kHost = QStringLiteral("http://occasion-diary.test");
const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kTripsPath = QStringLiteral("/api/collections/trips/records");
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
                    const QString &country, const QString &id = QString())
{
    QJsonObject day;
    day.insert(QStringLiteral("id"),
               id.isNull() ? QStringLiteral("day_") + date : id);
    day.insert(QStringLiteral("date"), date);
    day.insert(QStringLiteral("kind"), kind);
    day.insert(QStringLiteral("place_name"), place);
    day.insert(QStringLiteral("country"), country);
    day.insert(QStringLiteral("scope"), QStringLiteral("scope_escape"));
    day.insert(QStringLiteral("segment_time_offset_min"), 0);
    return day;
}

QJsonObject halifaxDay()
{
    return dayJson(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                   QStringLiteral("Halifax"), QStringLiteral("Canada"));
}

QJsonObject sydneyDay()
{
    return dayJson(QStringLiteral("2026-09-29"), QStringLiteral("port"),
                   QStringLiteral("Sydney NS"), QStringLiteral("Canada"));
}

QJsonObject seaDay()
{
    return dayJson(QStringLiteral("2026-09-27"), QStringLiteral("sea"),
                   QStringLiteral("At sea"), QString());
}

QByteArray listBody(const QJsonArray &items, int page = 1, int totalPages = 1)
{
    QJsonObject root;
    root.insert(QStringLiteral("page"), page);
    root.insert(QStringLiteral("perPage"), 50);
    root.insert(QStringLiteral("totalItems"), items.size());
    root.insert(QStringLiteral("totalPages"), totalPages);
    root.insert(QStringLiteral("items"), items);
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

QByteArray oneTripList()
{
    QJsonArray items;
    items.append(escapeTripJson());
    return listBody(items);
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
    return listBody(items);
}

QByteArray halifaxAndSeaDaysBody()
{
    QJsonArray items;
    items.append(halifaxDay());
    items.append(seaDay());
    return listBody(items);
}

QByteArray halifaxEmptyAndSeaDaysBody()
{
    QJsonArray items;
    items.append(halifaxDay());
    items.append(dayJson(QStringLiteral("2026-09-26"), QStringLiteral("sea"),
                         QStringLiteral("Embark"), QString(), QStringLiteral("")));
    items.append(seaDay());
    return listBody(items);
}

int occasionGetsFor(const FakeArtworkTransport &fake, const QString &dayId)
{
    int n = 0;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method != QLatin1String("GET") || call.url.path() != kOccasionsPath)
            continue;
        const QUrlQuery q(call.url);
        if (q.queryItemValue(QStringLiteral("filter")).contains(dayId))
            ++n;
    }
    return n;
}

QByteArray segmentsBody()
{
    QJsonArray items;
    QJsonObject seg;
    seg.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    seg.insert(QStringLiteral("vehicle_name"), QStringLiteral("Norwegian Escape"));
    items.append(seg);
    return listBody(items);
}

QByteArray emptyListBody()
{
    return listBody(QJsonArray());
}

QJsonObject occasionItem(const QString &id, const QString &day, const QString &start,
                         const QString &label, const QString &kind,
                         const QString &dress = QString(),
                         const QString &end = QString())
{
    QJsonObject o;
    o.insert(QStringLiteral("id"), id);
    o.insert(QStringLiteral("day"), day);
    o.insert(QStringLiteral("start"), start);
    o.insert(QStringLiteral("label"), label);
    o.insert(QStringLiteral("kind"), kind);
    o.insert(QStringLiteral("dress_code"), dress);
    o.insert(QStringLiteral("end"), end);
    return o;
}

QJsonArray sixPortItems(const QString &dayId = QStringLiteral("day_2026-09-28"))
{
    QJsonArray items;
    items.append(occasionItem(QStringLiteral("o1"), dayId, QStringLiteral("08:00"),
                              QStringLiteral("Ashore / tender"), QStringLiteral("transit"),
                              QStringLiteral("casual"), QStringLiteral("09:00")));
    items.append(occasionItem(QStringLiteral("o2"), dayId, QStringLiteral("18:30"),
                              QString(), QStringLiteral("dinner"),
                              QStringLiteral("smart casual"), QStringLiteral("21:00")));
    items.append(occasionItem(QStringLiteral("o3"), dayId, QString(),
                              QStringLiteral("Pool / open deck"), QStringLiteral("pool"),
                              QStringLiteral("casual")));
    items.append(occasionItem(QStringLiteral("o4"), dayId, QStringLiteral("9:00"),
                              QStringLiteral("Bad"), QStringLiteral("other")));
    items.append(occasionItem(QStringLiteral("o5"), dayId, QStringLiteral("24:00"),
                              QStringLiteral("Bad"), QStringLiteral("other")));
    items.append(occasionItem(QStringLiteral("o6"), dayId, QStringLiteral("15:00"),
                              QStringLiteral("Return to ship"), QStringLiteral("transit"),
                              QStringLiteral("casual"), QStringLiteral("16:30")));
    return items;
}

QByteArray sixPortBody()
{
    return listBody(sixPortItems());
}

QJsonArray threeSeaItems(const QString &dayId = QStringLiteral("day_2026-09-27"))
{
    QJsonArray items;
    items.append(occasionItem(QStringLiteral("s1"), dayId, QStringLiteral("08:00"),
                              QStringLiteral("Breakfast"), QStringLiteral("breakfast"),
                              QStringLiteral("casual")));
    items.append(occasionItem(QStringLiteral("s2"), dayId, QStringLiteral("12:00"),
                              QStringLiteral("Lunch"), QStringLiteral("lunch"),
                              QStringLiteral("casual")));
    items.append(occasionItem(QStringLiteral("s3"), dayId, QStringLiteral("18:30"),
                              QString(), QStringLiteral("dinner"),
                              QStringLiteral("smart casual")));
    return items;
}

void scriptHappyList(FakeArtworkTransport &fake)
{
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, halifaxDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, emptyListBody());
}

void scriptCalendarHappy(FakeArtworkTransport &fake)
{
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, halifaxDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
}

void scriptHalifaxAndSeaCalendar(FakeArtworkTransport &fake)
{
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, halifaxAndSeaDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
}

void seedHalifaxFive(FakeTripRepository &miss)
{
    DayRow row;
    row.date = QDate(2026, 9, 28);
    row.portTitle = QStringLiteral("Halifax, Canada");
    row.shipShortName = QStringLiteral("Escape");
    row.dayNumber = 3;
    row.dayCount = 17;
    row.liveDate = QDate(2026, 9, 28);
    Occasion breakfast;
    breakfast.name = QStringLiteral("Breakfast");
    Occasion offShip;
    offShip.name = QStringLiteral("Off the ship");
    Occasion walk;
    walk.name = QStringLiteral("Old Town walk");
    Occasion back;
    back.name = QStringLiteral("Back aboard");
    back.critical = true;
    Occasion dinner;
    dinner.name = QStringLiteral("Dinner");
    row.occasions = {breakfast, offShip, walk, back, dinner};
    miss.setVisibleDay(row);
}

void configure(DayTripRepository &repo)
{
    repo.setBaseUrl(kHost);
    repo.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    repo.setPassword(QStringLiteral("secret"));
}

void drainUntilReady(FakeArtworkTransport &fake, DayTripRepository &repo)
{
    for (int i = 0; i < 24; ++i) {
        if (repo.state() == SyncState::Ready
            || repo.state() == SyncState::Failed
            || repo.state() == SyncState::Offline)
            return;
        const int n = fake.calls().size();
        fake.deliverAll();
        if (fake.calls().size() == n)
            return;
    }
}

const Occasion *byName(const QVector<Occasion> &rows, const QString &name)
{
    for (const Occasion &row : rows) {
        if (row.name == name)
            return &row;
    }
    return nullptr;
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

} // namespace

void TstOccasionRepository::initTestCase()
{
    qRegisterMetaType<ArtworkReply>();
}

void TstOccasionRepository::emptyUrlPaintsMissPathAndIssuesNoOccasionGet()
{
    FakeArtworkTransport fake;
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    repo.setPassword(QStringLiteral("secret"));
    repo.refresh();
    QCOMPARE(repo.state(), SyncState::Idle);
    QCOMPARE(repo.occasions().size(), 5);
    QCOMPARE(fake.calls().size(), 0);
}

void TstOccasionRepository::leftoverCachePlusEmptyUrlStillFixtureFive()
{
    FakeArtworkTransport fake;
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    occCache.upsertDay(QStringLiteral("2026-09-28"), QStringLiteral("day_2026-09-28"),
                       sixPortItems());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    repo.refresh();
    QCOMPARE(repo.state(), SyncState::Idle);
    QCOMPARE(repo.occasions().size(), 5);
    QCOMPARE(repo.occasions().at(3).name, QStringLiteral("Back aboard"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);
}

void TstOccasionRepository::nullVisibleDayIsEmptyNoGet()
{
    FakeArtworkTransport fake;
    FakeTripRepository miss;
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    QVERIFY(repo.occasions().isEmpty());
    QCOMPARE(fake.calls().size(), 0);
}

void TstOccasionRepository::refreshReturnsBeforeFakeDelivers()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    QSignalSpy spy(fake.transportSignals(), &AssetTransportSignals::finished);
    configure(repo);
    repo.refresh();
    QCOMPARE(spy.count(), 0);
}

void TstOccasionRepository::list200WithSixItemsMapsPersistsAndMarksReturnCritical()
{
    FakeArtworkTransport fake;
    scriptCalendarHappy(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, sixPortBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QTRY_COMPARE(repo.occasions().size(), 6);
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    const ArtworkCall *call = nthGet(fake, kOccasionsPath, 0);
    QVERIFY(call);
    QCOMPARE(call->bearer, QStringLiteral("tok-1"));
    const QUrlQuery q(call->url);
    QCOMPARE(q.queryItemValue(QStringLiteral("sort")), QStringLiteral("+start"));
    QCOMPARE(q.queryItemValue(QStringLiteral("perPage")), QStringLiteral("50"));
    QVERIFY(q.queryItemValue(QStringLiteral("filter"))
                .contains(QStringLiteral("day = \"day_2026-09-28\"")));
    const Occasion *ret = byName(repo.occasions(), QStringLiteral("Return to ship"));
    QVERIFY(ret);
    QCOMPARE(ret->critical, true);
    QCOMPARE(ret->id, QStringLiteral("o6"));
    QCOMPARE(ret->dayId, QStringLiteral("day_2026-09-28"));
    QCOMPARE(ret->start, QStringLiteral("15:00"));
    const Occasion *ashore = byName(repo.occasions(), QStringLiteral("Ashore / tender"));
    QVERIFY(ashore);
    QCOMPARE(ashore->critical, false);
    QCOMPARE(occCache.itemsFor(QStringLiteral("2026-09-28")).size(), 6);
}

void TstOccasionRepository::empty200WithLastGoodClearsDateNotFixtureFive()
{
    FakeArtworkTransport fake;
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    occCache.upsertDay(QStringLiteral("2026-09-28"), QStringLiteral("day_2026-09-28"),
                       sixPortItems());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    QCOMPARE(repo.occasions().size(), 6);
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QTRY_COMPARE(repo.occasions().size(), 0);
    QCOMPARE(occCache.itemsFor(QStringLiteral("2026-09-28")).size(), 0);
}

void TstOccasionRepository::empty200WithoutLastGoodIsEmpty()
{
    FakeArtworkTransport fake;
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QTRY_COMPARE(repo.occasions().size(), 0);
}

void TstOccasionRepository::list500WithLastGoodKeepsRowsAndCalendarReady()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptCalendarHappy(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 500,
                QByteArrayLiteral("{\"code\":500}"));
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    occCache.upsertDay(QStringLiteral("2026-09-28"), QStringLiteral("day_2026-09-28"),
                       sixPortItems());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    QSignalSpy done(fake.transportSignals(), &AssetTransportSignals::finished);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(repo.occasions().size(), 6);
    const int before = done.count();
    fake.deliverAll();
    QTRY_COMPARE(done.count(), before + 1);
    QCOMPARE(repo.occasions().size(), 6);
    QCOMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.lastError().code.isEmpty());
    QCOMPARE(occCache.itemsFor(QStringLiteral("2026-09-28")).size(), 6);
}

void TstOccasionRepository::statusZeroWithLastGoodKeepsRowsAndCalendarReady()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptCalendarHappy(fake);
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    occCache.upsertDay(QStringLiteral("2026-09-28"), QStringLiteral("day_2026-09-28"),
                       sixPortItems());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    QSignalSpy done(fake.transportSignals(), &AssetTransportSignals::finished);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    const int before = done.count();
    fake.deliverAll();
    QTRY_COMPARE(done.count(), before + 1);
    QCOMPARE(repo.occasions().size(), 6);
    QCOMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.lastError().code != QStringLiteral("offline"));
}

void TstOccasionRepository::emptyDayIdIssuesNoOccasionRequest()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    QJsonArray days;
    days.append(dayJson(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                        QStringLiteral("Halifax"), QStringLiteral("Canada"),
                        QStringLiteral("")));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(days, 1, 0));
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.visibleDay());
    QVERIFY(repo.visibleDay()->id.isEmpty());
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);
}

void TstOccasionRepository::filterQuotesQuoteInDayId()
{
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    const QString id = QStringLiteral("say\"hi");
    QJsonArray days;
    days.append(dayJson(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                        QStringLiteral("Halifax"), QStringLiteral("Canada"), id));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(days, 1, 0));
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, emptyListBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    const ArtworkCall *call = nthGet(fake, kOccasionsPath, 0);
    QVERIFY(call);
    const QString filter =
        QUrlQuery(call->url).queryItemValue(QStringLiteral("filter"));
    QVERIFY(filter.contains(QStringLiteral("\\\"")));
}

void TstOccasionRepository::visibleDateMismatchWithoutOverlayIsEmptyNotHalifax()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, twoDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, emptyListBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    QVERIFY(repo.selectDate(QDate(2026, 9, 29)));
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 29));
    QCOMPARE(repo.occasions().size(), 0);
}

void TstOccasionRepository::statusZeroDoesNotPersistEmptyArray()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptCalendarHappy(fake);
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    occCache.upsertDay(QStringLiteral("2026-09-28"), QStringLiteral("day_2026-09-28"),
                       sixPortItems());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    fake.deliverAll();
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    QCOMPARE(occCache.itemsFor(QStringLiteral("2026-09-28")).size(), 6);
    QVERIFY(!occCache.itemsFor(QStringLiteral("2026-09-28")).isEmpty());
}

void TstOccasionRepository::nullOccasionCacheStillMapsInMemory()
{
    FakeArtworkTransport fake;
    scriptCalendarHappy(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, sixPortBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    DayIdentityCache dayCache(daysTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, nullptr);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.state(), SyncState::Ready);
    QTRY_COMPARE(repo.occasions().size(), 6);
    QVERIFY(byName(repo.occasions(), QStringLiteral("Return to ship")));
}

void TstOccasionRepository::inFlightCoalesceSameDateAddsZeroGets()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    repo.selectDate(QDate(2026, 9, 28));
    repo.selectLiveDay();
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
}

void TstOccasionRepository::lastGoodResolvedStillRelistsVisibleOnCompleteLive()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptCalendarHappy(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, sixPortBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    QJsonArray leftover;
    leftover.append(occasionItem(QStringLiteral("old"),
                                 QStringLiteral("day_2026-09-28"),
                                 QStringLiteral("08:00"),
                                 QStringLiteral("stale leftover"),
                                 QStringLiteral("other")));
    occCache.upsertDay(QStringLiteral("2026-09-28"), QStringLiteral("day_2026-09-28"),
                       leftover);
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    QCOMPARE(repo.occasions().size(), 1);
    QCOMPARE(repo.occasions().at(0).name, QStringLiteral("stale leftover"));
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    fake.deliverAll();
    QTRY_COMPARE(repo.occasions().size(), 6);
    QVERIFY(byName(repo.occasions(), QStringLiteral("Return to ship")));
    QCOMPARE(occCache.itemsFor(QStringLiteral("2026-09-28")).size(), 6);
}

void TstOccasionRepository::mapperVersionOtherThanOneStillRemaps()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    QJsonObject root;
    root.insert(QStringLiteral("mapper_version"), 2);
    root.insert(QStringLiteral("not-a-date"), QStringLiteral("skip"));
    QJsonObject day;
    day.insert(QStringLiteral("day_id"), QStringLiteral("day_2026-09-28"));
    day.insert(QStringLiteral("items"), sixPortItems());
    root.insert(QStringLiteral("2026-09-28"), day);
    root.insert(QStringLiteral("2026-09-30"), QStringLiteral("not-object"));
    QVERIFY(occCache.write(root));
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    QCOMPARE(repo.occasions().size(), 6);
    const Occasion *ret = byName(repo.occasions(), QStringLiteral("Return to ship"));
    QVERIFY(ret);
    QCOMPARE(ret->critical, true);
    drainUntilReady(fake, repo);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
}

void TstOccasionRepository::idleAfterConfiguredReturnsFixtureAndStopsGets()
{
    FakeArtworkTransport fake;
    scriptCalendarHappy(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, sixPortBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    QTRY_COMPARE(repo.occasions().size(), 6);
    const int n = fake.count(QStringLiteral("GET"), kOccasionsPath);
    repo.setBaseUrl(QString());
    repo.refresh();
    QCOMPARE(repo.state(), SyncState::Idle);
    QCOMPARE(repo.occasions().size(), 5);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), n);
}

void TstOccasionRepository::pagerUnresolvedDateStartsGetResolvedDoesNot()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, twoDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, emptyListBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    QVERIFY(repo.selectNextDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 29));
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 2);
    fake.deliverAll();
    QTRY_COMPARE(repo.occasions().size(), 0);
    const int after = fake.count(QStringLiteral("GET"), kOccasionsPath);
    QVERIFY(repo.selectPrevDay());
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 28));
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), after);
    repo.selectDate(QDate(2026, 9, 29));
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), after);
}

void TstOccasionRepository::prefetchWritesOtherDatesDoesNotChangeVisibleRows()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, halifaxAndSeaDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    ArtworkReply visibleReply;
    visibleReply.status = 200;
    visibleReply.body = sixPortBody();
    fake.scriptOnce(QStringLiteral("GET"), kOccasionsPath, visibleReply);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, listBody(threeSeaItems()));
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    QCOMPARE(occasionGetsFor(fake, QStringLiteral("day_2026-09-28")), 1);
    QCOMPARE(occasionGetsFor(fake, QStringLiteral("day_2026-09-27")), 0);

    QSignalSpy changed(&sigs, &TripRepositorySignals::changed);
    fake.deliverAll();
    QCOMPARE(repo.occasions().size(), 6);
    QVERIFY(byName(repo.occasions(), QStringLiteral("Return to ship")));
    const int afterVisibleChanged = changed.count();

    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 2);
    QCOMPARE(occasionGetsFor(fake, QStringLiteral("day_2026-09-27")), 1);

    fake.deliverAll();
    QCOMPARE(repo.occasions().size(), 6);
    QVERIFY(byName(repo.occasions(), QStringLiteral("Return to ship")));
    QCOMPARE(changed.count(), afterVisibleChanged);
    QCOMPARE(occCache.itemsFor(QStringLiteral("2026-09-27")).size(), 3);
}

void TstOccasionRepository::prefetchDoesNotStartOnCompleteLive()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHalifaxAndSeaCalendar(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, emptyListBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    QCOMPARE(occasionGetsFor(fake, QStringLiteral("day_2026-09-27")), 0);
    fake.deliverAll();
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 2);
    QCOMPARE(occasionGetsFor(fake, QStringLiteral("day_2026-09-27")), 1);
}

void TstOccasionRepository::prefetchSkipsEmptyIds()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, halifaxEmptyAndSeaDaysBody());
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, emptyListBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    fake.deliverAll();
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 2);
    QCOMPARE(occasionGetsFor(fake, QStringLiteral("day_2026-09-27")), 1);
    QCOMPARE(occasionGetsFor(fake, QStringLiteral("day_2026-09-28")), 1);
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method != QLatin1String("GET") || call.url.path() != kOccasionsPath)
            continue;
        const QString filter =
            QUrlQuery(call.url).queryItemValue(QStringLiteral("filter"));
        QVERIFY(!filter.contains(QStringLiteral("day = \"\"")));
    }
}

void TstOccasionRepository::prefetchSkipsResolvedDates()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHalifaxAndSeaCalendar(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, emptyListBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    occCache.upsertDay(QStringLiteral("2026-09-27"), QStringLiteral("day_2026-09-27"),
                       threeSeaItems());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    fake.deliverAll();
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    QCOMPARE(occasionGetsFor(fake, QStringLiteral("day_2026-09-27")), 0);
}

void TstOccasionRepository::prefetchSkipsInFlightDates()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHalifaxAndSeaCalendar(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, emptyListBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    QVERIFY(repo.selectDate(QDate(2026, 9, 27)));
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 2);
    fake.deliverAll();
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 2);
}

void TstOccasionRepository::prefetchFailureSkipsThatDate()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHalifaxAndSeaCalendar(fake);
    ArtworkReply visibleReply;
    visibleReply.status = 200;
    visibleReply.body = sixPortBody();
    fake.scriptOnce(QStringLiteral("GET"), kOccasionsPath, visibleReply);
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    fake.deliverAll();
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 2);
    QCOMPARE(repo.occasions().size(), 6);
    fake.deliverAll();
    QCOMPARE(repo.occasions().size(), 6);
    QVERIFY(byName(repo.occasions(), QStringLiteral("Return to ship")));
    QVERIFY(occCache.itemsFor(QStringLiteral("2026-09-27")).isEmpty());
}

void TstOccasionRepository::refreshBefore60sIssuesNoSecondVisibleGet()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    fake.deliverAll();
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    QTest::qWait(30);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
}

void TstOccasionRepository::refreshAfterIntervalIssuesSecondVisibleGet()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptCalendarHappy(fake);
    ArtworkReply first;
    first.status = 200;
    first.body = sixPortBody();
    fake.scriptOnce(QStringLiteral("GET"), kOccasionsPath, first);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, emptyListBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    fake.deliverAll();
    QCOMPARE(repo.occasions().size(), 6);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    QSignalSpy changed(&sigs, &TripRepositorySignals::changed);
    repo.setOccasionRefreshIntervalMs(1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 2);
    QCOMPARE(occasionGetsFor(fake, QStringLiteral("day_2026-09-28")), 2);
    fake.deliverAll();
    QTRY_COMPARE(repo.occasions().size(), 0);
    QVERIFY(changed.count() >= 1);
}

void TstOccasionRepository::timerTickWhileInFlightAddsZeroGets()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    repo.setOccasionRefreshIntervalMs(1);
    QTest::qWait(30);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
}

void TstOccasionRepository::idleStopsOccasionTimer()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    fake.deliverAll();
    const int n = fake.count(QStringLiteral("GET"), kOccasionsPath);
    repo.setOccasionRefreshIntervalMs(1);
    repo.setBaseUrl(QString());
    repo.refresh();
    QCOMPARE(repo.state(), SyncState::Idle);
    QTest::qWait(30);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), n);
}

void TstOccasionRepository::dayFlipToPrefetchedSeaPaintsSeedWithoutNewGet()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHalifaxAndSeaCalendar(fake);
    ArtworkReply visibleReply;
    visibleReply.status = 200;
    visibleReply.body = sixPortBody();
    fake.scriptOnce(QStringLiteral("GET"), kOccasionsPath, visibleReply);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, listBody(threeSeaItems()));
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    fake.deliverAll();
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 2);
    fake.deliverAll();
    QCOMPARE(occCache.itemsFor(QStringLiteral("2026-09-27")).size(), 3);
    const int n = fake.count(QStringLiteral("GET"), kOccasionsPath);
    QVERIFY(repo.selectDate(QDate(2026, 9, 27)));
    QCOMPARE(repo.visibleDay()->date, QDate(2026, 9, 27));
    QCOMPARE(repo.occasions().size(), 3);
    QVERIFY(byName(repo.occasions(), QStringLiteral("Breakfast")));
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), n);
}

void TstOccasionRepository::visibleOccasionReplyWritesPipelineLog()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptCalendarHappy(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, sixPortBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    QTemporaryDir logTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    const QString logPath = logTmp.filePath(QStringLiteral("artwork-pipeline.log"));
    ArtworkPipelineLog::instance().setPath(logPath);
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    fake.deliverAll();
    QCOMPARE(repo.occasions().size(), 6);
    ArtworkPipelineLog::instance().setPath(QString());
    QFile logFile(logPath);
    QVERIFY(logFile.open(QIODevice::ReadOnly));
    const QByteArray text = logFile.readAll();
    QVERIFY(QString::fromUtf8(text).contains(
        QStringLiteral("occasion-list ready 2026-09-28 6 live")));
}

void TstOccasionRepository::nullSignalsSkipsTimer()
{
    FakeArtworkTransport fake;
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, nullptr, &dayCache, &occCache);
    repo.setOccasionRefreshIntervalMs(1);
    repo.setOccasionRefreshIntervalMs(0);
    repo.refresh();
    QCOMPARE(repo.occasions().size(), 5);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);
}

void TstOccasionRepository::intervalZeroStopsTimer()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    fake.deliverAll();
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    repo.setOccasionRefreshIntervalMs(1);
    repo.setOccasionRefreshIntervalMs(0);
    QTest::qWait(30);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
}

void TstOccasionRepository::timerTickWithEmptyDayIdAddsZeroGets()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    QJsonArray days;
    days.append(dayJson(QStringLiteral("2026-09-28"), QStringLiteral("port"),
                        QStringLiteral("Halifax"), QStringLiteral("Canada"),
                        QStringLiteral("")));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(days, 1, 0));
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    repo.setOccasionRefreshIntervalMs(1);
    QTest::qWait(30);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);
}

void TstOccasionRepository::timerTickAfterClearedUrlAddsZeroGets()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHappyList(fake);
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    fake.deliverAll();
    const int n = fake.count(QStringLiteral("GET"), kOccasionsPath);
    repo.setOccasionRefreshIntervalMs(1);
    repo.setBaseUrl(QString());
    QTest::qWait(30);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), n);
}

void TstOccasionRepository::timerSameItemsDoesNotEmitChanged()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptCalendarHappy(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, sixPortBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    fake.deliverAll();
    QCOMPARE(repo.occasions().size(), 6);
    QSignalSpy changed(&sigs, &TripRepositorySignals::changed);
    repo.setOccasionRefreshIntervalMs(1);
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 2);
    fake.deliverAll();
    QCOMPARE(repo.occasions().size(), 6);
    QCOMPARE(changed.count(), 0);
}

void TstOccasionRepository::visibleFailureStillPrefetchesOtherDates()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHalifaxAndSeaCalendar(fake);
    ArtworkReply failed;
    failed.status = 500;
    failed.body = QByteArrayLiteral("{\"code\":500}");
    fake.scriptOnce(QStringLiteral("GET"), kOccasionsPath, failed);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, listBody(threeSeaItems()));
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    fake.deliverAll();
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 2);
    QCOMPARE(repo.occasions().size(), 5);
    fake.deliverAll();
    QCOMPARE(repo.occasions().size(), 5);
    QCOMPARE(occCache.itemsFor(QStringLiteral("2026-09-27")).size(), 3);
}

void TstOccasionRepository::prefetchCapsAtSeventeenOtherDays()
{
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, oneTripList());
    QJsonArray days;
    days.append(halifaxDay());
    for (int i = 0; i < 18; ++i) {
        const QString date = QDate(2026, 10, 1).addDays(i).toString(Qt::ISODate);
        days.append(dayJson(date, QStringLiteral("sea"), QStringLiteral("At sea"),
                            QString()));
    }
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(days));
    scriptReply(fake, QStringLiteral("GET"), kSegsPath, 200, segmentsBody());
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, emptyListBody());
    FakeTripRepository miss;
    seedHalifaxFive(miss);
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, &miss, &sigs, &dayCache, &occCache);
    configure(repo);
    repo.refresh();
    drainUntilReady(fake, repo);
    QCOMPARE(repo.state(), SyncState::Ready);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    fake.deliverAll();
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 18);
    QCOMPARE(occasionGetsFor(fake, QStringLiteral("day_2026-10-18")), 0);
}

void TstOccasionRepository::idleWithoutMissPathLogsEmpty()
{
    FakeArtworkTransport fake;
    TripRepositorySignals sigs;
    QTemporaryDir daysTmp;
    QTemporaryDir occTmp;
    DayIdentityCache dayCache(daysTmp.path());
    OccasionCache occCache(occTmp.path());
    DayTripRepository repo(fake, nullptr, &sigs, &dayCache, &occCache);
    repo.refresh();
    QCOMPARE(repo.state(), SyncState::Idle);
    QVERIFY(repo.occasions().isEmpty());
    QCOMPARE(fake.calls().size(), 0);
}

QTEST_MAIN(TstOccasionRepository)
#include "tst_occasion_repository.moc"
