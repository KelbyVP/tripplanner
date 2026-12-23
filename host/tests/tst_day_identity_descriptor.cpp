// Brief 10 seam 3: the day-identity descriptor run by AssetChannel.
// Fake transport only. No Network module on this binary (K18).
#include "TpNoModalDialogs.h"
#include "TpSegmentScript.h"

#include <QtTest>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QUrlQuery>

#include "AssetChannel.h"
#include "AssetDescriptor.h"
#include "DayIdentity.h"
#include "DayIdentityCache.h"
#include "DayIdentityDescriptor.h"
#include "DayIdentityProject.h"
#include "fake/FakeArtworkTransport.h"

class TstDayIdentityDescriptor : public QObject
{
    Q_OBJECT

private slots:
    void descriptorIsAValueNotAChannelClass();
    void tripListUrlSortsByStartWithFiftyPerPage();
    void tripByIdUrlAddressesOneRecord();
    void dayListUrlFiltersTheTripSortsByDateAndPages();
    void pickTripTakesTheOnlyRow();
    void pickTripMatchesTheReservationAmongTwo();
    void pickTripRefusesZeroManyAndAnUnmatchedReservation();

    void idleWithoutUrlOrPasswordMakesNoRequestAndNoCacheRead();
    void refreshWhileIdleStaysIdleAndMakesNoRequest();
    void artworkDescriptorHasNoCalendarSoEnsureIdentityIsANoop();

    void aReadReturnsBeforeTheFakeTransportReplies();
    void lastGoodPaintsBeforeTheNetworkAnswers();
    void authOneTripAndSeventeenDaysProjectsHalifaxLive();
    void shipTimeOffsetReachesTheCacheFileAndTheProjectedRow();
    void tripIdHitsTheRecordEndpointThenListsDays();
    void lastGoodFromAnotherTripIsNotPainted();
    void reservationPicksAmongTwoTrips();
    void twoPagesConcatenateAndTheSecondGetIsPageTwo();
    void aReadWhileReadyMakesNoExtraRequest();
    void aSecondRefreshWhileOneIsInFlightMakesOneRequest();
    void liveDateOverrideWinsOverTheStoredLiveDate();

    void authFailKeepsLastGoodAndReportsFailed();
    void statusZeroKeepsTheOverlayAndReportsOffline();
    void tripIdMissMakesNoDaysGet_data();
    void tripIdMissMakesNoDaysGet();
    void tripLookupFailuresKeepLastGood_data();
    void tripLookupFailuresKeepLastGood();
    void dayListFailuresKeepLastGood_data();
    void dayListFailuresKeepLastGood();
    // K-12: the segment list is the fourth request of the refresh, and it fails
    // the refresh rather than degrading a day's vehicle name to empty.
    void segmentListFailuresKeepLastGood_data();
    void segmentListFailuresKeepLastGood();
    void segmentPagesConcatenateAndTheSecondGetIsPageTwo();
    void emptyDaysAfterTwoHundredDoesNotOverwriteLastGood();
    void everyRowUnusableIsAnEmptyCalendar();
    void anEmptyCacheRootNeitherReadsNorWritesAFile();

    // Review round 1. Both paged identity lists sort on a column that is not
    // unique, and a pager over a non-total order can drop a row between pages.
    void bothPagedIdentityListsSortOnATotalOrder();
    // Review round 1. AssetIdentityOps is eight slots now; the path is gated on
    // one of them, so a descriptor that fills some is a null call.
    void aHalfWiredIdentityDescriptorFailsByNameAndMakesNoRequest();
    void aHalfWiredIdentityDescriptorFailsRefreshByNameAndMakesNoRequest();

    // Review round 2. Both pagers read `items` by coercion, so a 200 that is
    // not a list page at all reads as a page with no rows.
    void aTwoHundredThatIsNotAListPageFailsTheSegmentWalk_data();
    void aTwoHundredThatIsNotAListPageFailsTheSegmentWalk();
    void aTwoHundredThatIsNotAListPageFailsTheDayWalkMidPage();

    void neitherNewTestBinaryLinksTheNetworkModule();
};

namespace {

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kTripsPath = QStringLiteral("/api/collections/trips/records");
const QString kTripPath = QStringLiteral("/api/collections/trips/records/trip-escape");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");
const QString kHost = QStringLiteral("http://day-identity.test");

const QDate kStart(2026, 9, 26);
const QDate kHalifax(2026, 9, 28);

void scriptReply(FakeArtworkTransport &fake, const QString &method, const QString &path,
                 int status, const QByteArray &body)
{
    ArtworkReply reply;
    reply.status = status;
    reply.body = body;
    fake.script(method, path, reply);
}

void scriptStatusZero(FakeArtworkTransport &fake, const QString &method, const QString &path)
{
    ArtworkReply reply;
    reply.status = 0;
    reply.error = QStringLiteral("host unreachable");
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
    trip.insert(QStringLiteral("id"), QStringLiteral("trip-escape"));
    trip.insert(QStringLiteral("name"),
                QStringLiteral("Norwegian Escape - New York to Barcelona"));
    trip.insert(QStringLiteral("ship"), QStringLiteral("Norwegian Escape"));
    trip.insert(QStringLiteral("reservation"), QStringLiteral("65851725"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26 00:00:00.000Z"));
    trip.insert(QStringLiteral("end"), QStringLiteral("2026-10-12 00:00:00.000Z"));
    return trip;
}

QJsonObject dayJson(const QString &id, const QString &date, const QString &kind,
                    const QString &port, const QString &country, int offset = 0)
{
    QJsonObject day;
    day.insert(QStringLiteral("id"), id);
    day.insert(QStringLiteral("date"), date + QStringLiteral(" 00:00:00.000Z"));
    day.insert(QStringLiteral("kind"), kind);
    day.insert(QStringLiteral("place_name"), port);
    day.insert(QStringLiteral("country"), country);
    day.insert(QStringLiteral("scope"), QStringLiteral("scope-escape"));
    day.insert(QStringLiteral("segment_time_offset_min"), offset);
    return day;
}

/// The seventeen seeded Escape days.
QJsonArray escapeDayItems()
{
    struct Def { const char *date; const char *kind; const char *port; const char *country; };
    static const Def defs[] = {
        {"2026-09-26", "embark", "New York", "USA"},
        {"2026-09-27", "sea", "Atlantic", ""},
        {"2026-09-28", "port", "Halifax", "Canada"},
        {"2026-09-29", "port", "Sydney NS", "Canada"},
        {"2026-09-30", "sea", "Atlantic crossing", ""},
        {"2026-10-01", "sea", "Atlantic crossing", ""},
        {"2026-10-02", "sea", "Atlantic crossing", ""},
        {"2026-10-03", "sea", "Atlantic crossing", ""},
        {"2026-10-04", "port", "Ponta Delgada", "Portugal"},
        {"2026-10-05", "sea", "Atlantic crossing", ""},
        {"2026-10-06", "port", "Madeira", "Portugal"},
        {"2026-10-07", "port", "Gibraltar", "UK territory"},
        {"2026-10-08", "port", "Motril", "Spain"},
        {"2026-10-09", "port", "Melilla", "Spain"},
        {"2026-10-10", "port", "Ibiza", "Spain"},
        {"2026-10-11", "port", "Palma de Mallorca", "Spain"},
        {"2026-10-12", "disembark", "Barcelona", "Spain"},
    };
    QJsonArray items;
    int n = 0;
    for (const Def &def : defs) {
        items.append(dayJson(QStringLiteral("day-%1").arg(++n, 2, 10, QLatin1Char('0')),
                             QLatin1String(def.date), QLatin1String(def.kind),
                             QLatin1String(def.port), QLatin1String(def.country)));
    }
    return items;
}

QByteArray listBody(const QJsonArray &items, int page = 1, int totalPages = 1)
{
    QJsonObject body;
    body.insert(QStringLiteral("page"), page);
    body.insert(QStringLiteral("perPage"), 50);
    body.insert(QStringLiteral("totalPages"), totalPages);
    body.insert(QStringLiteral("totalItems"), items.size());
    body.insert(QStringLiteral("items"), items);
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

/// K-12. The Escape's one leg, as a `segments` item. Same rows the fake
/// transport answers with, so the cached path and the live path agree.
QJsonObject segmentJson(const QString &id, const QString &kind, const QString &start,
                        const QString &end, const QString &vehicle)
{
    QJsonObject segment;
    segment.insert(QStringLiteral("id"), id);
    segment.insert(QStringLiteral("kind"), kind);
    segment.insert(QStringLiteral("start"), start);
    segment.insert(QStringLiteral("end"), end);
    segment.insert(QStringLiteral("vehicle_name"), vehicle);
    return segment;
}

QJsonArray escapeSegmentItems()
{
    QJsonArray items;
    items.append(segmentJson(QStringLiteral("seg-sail"), QStringLiteral("sail"),
                             QStringLiteral("2026-09-26 00:00:00.000Z"),
                             QStringLiteral("2026-10-12 00:00:00.000Z"),
                             QStringLiteral("Norwegian Escape")));
    return items;
}

QByteArray tripListBody(const QJsonArray &items)
{
    return listBody(items);
}

void scriptHappyPath(FakeArtworkTransport &fake)
{
    scriptAuthOk(fake);
    QJsonArray trips;
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, tripListBody(trips));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(escapeDayItems()));
    // K-12: the sailing leg the whole calendar sits inside.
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

/// A last-good file with the whole Escape calendar already on disk.
DayIdentitySnapshot writeLastGood(const QString &root)
{
    const DayIdentitySnapshot snapshot = DayIdentityProject::projectSnapshot(
        escapeTripJson(), escapeDayItems(), escapeSegmentItems(), kHalifax);
    DayIdentityCache cache(root);
    const bool ok = cache.write(snapshot);
    Q_ASSERT(ok);
    Q_UNUSED(ok);
    return snapshot;
}

const DayIdentityRow *rowFor(const DayIdentitySnapshot &snapshot, const QDate &date)
{
    for (const DayIdentityRow &row : snapshot.days) {
        if (row.date == date)
            return &row;
    }
    return nullptr;
}

QUrlQuery queryOf(const QUrl &url)
{
    return QUrlQuery(url.query());
}

QString clientRoot()
{
    return QStringLiteral(TP_CLIENT_ROOT);
}

} // namespace

void TstDayIdentityDescriptor::descriptorIsAValueNotAChannelClass()
{
    QCOMPARE(QString(kDayIdentityDescriptor.name), QStringLiteral("day-identity"));
    QCOMPARE(QString(kDayIdentityDescriptor.collection), QStringLiteral("days"));
    QVERIFY(kDayIdentityDescriptor.readOnly);
    QVERIFY(!kDayIdentityDescriptor.binaryPayload);
    QVERIFY(kDayIdentityDescriptor.identity.tripByIdUrl != nullptr);
    QVERIFY(kDayIdentityDescriptor.identity.tripListUrl != nullptr);
    QVERIFY(kDayIdentityDescriptor.identity.listUrl != nullptr);
    // K-12 added this slot and this hand-written census did not gain it, which
    // is how a census rots. The all-or-nothing check below is the one that
    // cannot: it is written against the size of the struct.
    QVERIFY(kDayIdentityDescriptor.identity.segmentListUrl != nullptr);
    QVERIFY(kDayIdentityDescriptor.identity.pickTrip != nullptr);
    QVERIFY(kDayIdentityDescriptor.identity.projectAll != nullptr);
    QVERIFY(kDayIdentityDescriptor.identity.cacheRead != nullptr);
    QVERIFY(kDayIdentityDescriptor.identity.cacheWrite != nullptr);
    // Artwork and caption carry no calendar ops, so the identity path is inert
    // for them. One channel class, N descriptors.
    QVERIFY(kArtworkDescriptor.identity.listUrl == nullptr);
    QVERIFY(kCaptionDescriptor.identity.listUrl == nullptr);
}

void TstDayIdentityDescriptor::tripListUrlSortsByStartWithFiftyPerPage()
{
    const QUrl url = kDayIdentityDescriptor.identity.tripListUrl(QUrl(kHost));
    QCOMPARE(url.path(), kTripsPath);
    const QUrlQuery query = queryOf(url);
    QCOMPARE(query.queryItemValue(QStringLiteral("sort")), QStringLiteral("+start"));
    QCOMPARE(query.queryItemValue(QStringLiteral("perPage")), QStringLiteral("50"));
}

void TstDayIdentityDescriptor::tripByIdUrlAddressesOneRecord()
{
    const QUrl url = kDayIdentityDescriptor.identity.tripByIdUrl(
        QUrl(kHost), QStringLiteral("trip-escape"));
    QCOMPARE(url.path(), kTripPath);
    QVERIFY(url.query().isEmpty());
}

void TstDayIdentityDescriptor::dayListUrlFiltersTheTripSortsByDateAndPages()
{
    const QUrl first = kDayIdentityDescriptor.identity.listUrl(
        QUrl(kHost), QStringLiteral("trip-escape"), 1);
    QCOMPARE(first.path(), kDaysPath);
    const QUrlQuery firstQuery = queryOf(first);
    QCOMPARE(firstQuery.queryItemValue(QStringLiteral("filter"), QUrl::FullyDecoded),
             QStringLiteral("trip=\"trip-escape\""));
    QCOMPARE(firstQuery.queryItemValue(QStringLiteral("sort"), QUrl::FullyDecoded),
             QStringLiteral("+date,+id"));
    QCOMPARE(firstQuery.queryItemValue(QStringLiteral("perPage")), QStringLiteral("50"));
    QCOMPARE(firstQuery.queryItemValue(QStringLiteral("page")), QStringLiteral("1"));
    QVERIFY(!firstQuery.hasQueryItem(QStringLiteral("offset")));

    const QUrl second = kDayIdentityDescriptor.identity.listUrl(
        QUrl(kHost), QStringLiteral("trip-escape"), 2);
    QCOMPARE(queryOf(second).queryItemValue(QStringLiteral("page")), QStringLiteral("2"));
}

void TstDayIdentityDescriptor::pickTripTakesTheOnlyRow()
{
    QJsonArray items;
    items.append(escapeTripJson());
    const QJsonObject picked = kDayIdentityDescriptor.identity.pickTrip(items, QString());
    QCOMPARE(picked.value(QStringLiteral("id")).toString(), QStringLiteral("trip-escape"));
}

void TstDayIdentityDescriptor::pickTripMatchesTheReservationAmongTwo()
{
    QJsonObject other = escapeTripJson();
    other.insert(QStringLiteral("id"), QStringLiteral("trip-other"));
    other.insert(QStringLiteral("reservation"), QStringLiteral("11111111"));
    QJsonArray items;
    items.append(other);
    items.append(escapeTripJson());
    const QJsonObject picked =
        kDayIdentityDescriptor.identity.pickTrip(items, QStringLiteral("65851725"));
    QCOMPARE(picked.value(QStringLiteral("id")).toString(), QStringLiteral("trip-escape"));
}

void TstDayIdentityDescriptor::pickTripRefusesZeroManyAndAnUnmatchedReservation()
{
    QJsonObject other = escapeTripJson();
    other.insert(QStringLiteral("id"), QStringLiteral("trip-other"));
    other.insert(QStringLiteral("reservation"), QStringLiteral("11111111"));

    QJsonArray none;
    QVERIFY(kDayIdentityDescriptor.identity.pickTrip(none, QString()).isEmpty());
    QVERIFY(kDayIdentityDescriptor.identity.pickTrip(none, QStringLiteral("65851725"))
                .isEmpty());

    QJsonArray many;
    many.append(other);
    many.append(escapeTripJson());
    // K9: never guess among many trips.
    QVERIFY(kDayIdentityDescriptor.identity.pickTrip(many, QString()).isEmpty());
    QVERIFY(kDayIdentityDescriptor.identity.pickTrip(many, QStringLiteral("99999999"))
                .isEmpty());
}

void TstDayIdentityDescriptor::idleWithoutUrlOrPasswordMakesNoRequestAndNoCacheRead()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    FakeArtworkTransport fake;
    AssetChannel channel(fake, kDayIdentityDescriptor);
    channel.setCacheRoot(dir.path());
    channel.setPassword(QStringLiteral("secret"));
    channel.ensureIdentity();
    QCOMPARE(channel.identityState(), QStringLiteral("idle"));

    AssetChannel noPassword(fake, kDayIdentityDescriptor);
    noPassword.setCacheRoot(dir.path());
    noPassword.setBaseUrl(kHost);
    noPassword.ensureIdentity();
    QCOMPARE(noPassword.identityState(), QStringLiteral("idle"));

    // K6: an idle process never reads the file, even though one is on disk.
    QVERIFY(channel.identitySnapshot().days.isEmpty());
    QVERIFY(noPassword.identitySnapshot().days.isEmpty());
    QCOMPARE(fake.calls().size(), 0);
}

void TstDayIdentityDescriptor::refreshWhileIdleStaysIdleAndMakesNoRequest()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    FakeArtworkTransport fake;
    AssetChannel channel(fake, kDayIdentityDescriptor);
    channel.setCacheRoot(dir.path());
    channel.refresh();
    QCOMPARE(channel.identityState(), QStringLiteral("idle"));
    QVERIFY(channel.identitySnapshot().days.isEmpty());
    QCOMPARE(fake.calls().size(), 0);
}

void TstDayIdentityDescriptor::artworkDescriptorHasNoCalendarSoEnsureIdentityIsANoop()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();
    channel.refresh();
    QCOMPARE(channel.identityState(), QStringLiteral("idle"));
    QVERIFY(channel.identitySnapshot().days.isEmpty());
    QCOMPARE(fake.calls().size(), 0);
}

void TstDayIdentityDescriptor::aReadReturnsBeforeTheFakeTransportReplies()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHappyPath(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();

    // K2: the call returned, the reply has not. Nothing blocked the caller.
    QCOMPARE(channel.identityState(), QStringLiteral("checking"));
    QVERIFY(channel.identitySnapshot().days.isEmpty());
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);

    fake.deliverAll(); // auth
    fake.deliverAll(); // trip list
    fake.deliverAll(); // day list
    fake.deliverAll(); // segment list (K-12)
    QCOMPARE(channel.identityState(), QStringLiteral("ready"));
    QCOMPARE(channel.identitySnapshot().days.size(), 17);
}

void TstDayIdentityDescriptor::lastGoodPaintsBeforeTheNetworkAnswers()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHappyPath(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();

    QCOMPARE(channel.identityState(), QStringLiteral("checking"));
    QCOMPARE(channel.identitySnapshot().days.size(), 17);
    QVERIFY(channel.identityIsLastGood());

    fake.deliverAll();
    fake.deliverAll();
    fake.deliverAll();
    fake.deliverAll(); // segment list (K-12)
    QCOMPARE(channel.identityState(), QStringLiteral("ready"));
    QVERIFY(!channel.identityIsLastGood());
}

void TstDayIdentityDescriptor::authOneTripAndSeventeenDaysProjectsHalifaxLive()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptHappyPath(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));

    const DayIdentitySnapshot &snapshot = channel.identitySnapshot();
    QCOMPARE(snapshot.days.size(), 17);
    QCOMPARE(snapshot.segments.size(), 1);
    QCOMPARE(snapshot.trip.start, kStart);
    QCOMPARE(snapshot.trip.dayCount, 17);
    QCOMPARE(snapshot.liveDate, kHalifax);
    QVERIFY(channel.identityLastError().isEmpty());

    const DayIdentityRow *halifax = rowFor(snapshot, kHalifax);
    QVERIFY(halifax != nullptr);
    QCOMPARE(halifax->portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(halifax->dayNumber, 3);
    QCOMPARE(halifax->kind, QStringLiteral("port"));

    // Day 10 carries "Atlantic crossing", matching reference trip data.
    const DayIdentityRow *crossing = rowFor(snapshot, QDate(2026, 10, 5));
    QVERIFY(crossing != nullptr);
    QCOMPARE(crossing->portTitle, QStringLiteral("Atlantic crossing"));

    // The full calendar is on disk, not the visible day (K26).
    DayIdentitySnapshot fromDisk;
    QVERIFY(DayIdentityCache(dir.path()).read(&fromDisk));
    QCOMPARE(fromDisk.days.size(), 17);
}

void TstDayIdentityDescriptor::shipTimeOffsetReachesTheCacheFileAndTheProjectedRow()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    QJsonArray trips;
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, tripListBody(trips));
    QJsonArray items;
    items.append(dayJson(QStringLiteral("day-01"), QStringLiteral("2026-09-26"),
                         QStringLiteral("embark"), QStringLiteral("New York"),
                         QStringLiteral("USA"), 0));
    items.append(dayJson(QStringLiteral("day-03"), QStringLiteral("2026-09-28"),
                         QStringLiteral("port"), QStringLiteral("Halifax"),
                         QStringLiteral("Canada"), 360));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(items));
    TpSegmentScript::scriptNone(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));

    const DayIdentityRow *halifax = rowFor(channel.identitySnapshot(), kHalifax);
    QVERIFY(halifax != nullptr);
    QVERIFY(halifax->segmentTimeOffsetMin.has_value());
    QCOMPARE(halifax->segmentTimeOffsetMin.value(), 360);

    // TDD step 3.5: the calendar is one record in the shared store now, so the
    // days sit under records[0], not under the file's own root.
    QFile file(DayIdentityCache(dir.path()).filePath());
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QJsonArray records = QJsonDocument::fromJson(file.readAll())
                                   .object()
                                   .value(QStringLiteral("records"))
                                   .toArray();
    file.close();
    QCOMPARE(records.size(), 1);
    const QJsonArray stored =
        records.at(0).toObject().value(QStringLiteral("days")).toArray();
    QCOMPARE(stored.size(), 2);
    QCOMPARE(stored.at(1).toObject().value(QStringLiteral("segment_time_offset_min")).toInt(),
             360);
}

void TstDayIdentityDescriptor::tripIdHitsTheRecordEndpointThenListsDays()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripPath, 200,
                QJsonDocument(escapeTripJson()).toJson(QJsonDocument::Compact));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(escapeDayItems()));
    TpSegmentScript::scriptNone(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.setTripId(QStringLiteral("trip-escape"));
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));

    QCOMPARE(fake.count(QStringLiteral("GET"), kTripPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kTripsPath), 0);
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 1);
    QCOMPARE(channel.identitySnapshot().days.size(), 17);
}

void TstDayIdentityDescriptor::lastGoodFromAnotherTripIsNotPainted()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripPath, 404, QByteArrayLiteral("{}"));

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.setTripId(QStringLiteral("trip-other"));
    channel.ensureIdentity();
    QTRY_VERIFY(channel.identityState() != QStringLiteral("checking"));

    for (const DayIdentityRow &row : channel.identitySnapshot().days)
        QVERIFY(row.portName != QStringLiteral("Halifax"));
}

void TstDayIdentityDescriptor::reservationPicksAmongTwoTrips()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    QJsonObject other = escapeTripJson();
    other.insert(QStringLiteral("id"), QStringLiteral("trip-other"));
    other.insert(QStringLiteral("reservation"), QStringLiteral("11111111"));
    QJsonArray trips;
    trips.append(other);
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, tripListBody(trips));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(escapeDayItems()));
    TpSegmentScript::scriptNone(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.setReservation(QStringLiteral("65851725"));
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));
    QCOMPARE(channel.identitySnapshot().trip.id, QStringLiteral("trip-escape"));

    const QUrlQuery query = queryOf(fake.calls().last().url);
    QCOMPARE(query.queryItemValue(QStringLiteral("filter"), QUrl::FullyDecoded),
             QStringLiteral("trip=\"trip-escape\""));
}

void TstDayIdentityDescriptor::twoPagesConcatenateAndTheSecondGetIsPageTwo()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    QJsonArray trips;
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, tripListBody(trips));

    const QJsonArray all = escapeDayItems();
    QJsonArray first;
    QJsonArray second;
    for (int i = 0; i < all.size(); ++i)
        (i < 9 ? first : second).append(all.at(i));

    ArtworkReply page1;
    page1.status = 200;
    page1.body = listBody(first, 1, 2);
    ArtworkReply page2;
    page2.status = 200;
    page2.body = listBody(second, 2, 2);
    fake.scriptOnce(QStringLiteral("GET"), kDaysPath, page1);
    fake.scriptOnce(QStringLiteral("GET"), kDaysPath, page2);
    TpSegmentScript::scriptNone(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));

    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 2);
    const DayIdentitySnapshot &snapshot = channel.identitySnapshot();
    QCOMPARE(snapshot.days.size(), 17);
    QCOMPARE(snapshot.days.first().date, kStart);
    QCOMPARE(snapshot.days.last().date, QDate(2026, 10, 12));

    // The last call is the segment list now (K-12), so the day pager's second
    // page is the last call to the DAY path, named rather than counted.
    QUrl secondDayUrl;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method == QStringLiteral("GET") && call.url.path() == kDaysPath)
            secondDayUrl = call.url;
    }
    const QUrlQuery secondQuery = queryOf(secondDayUrl);
    QCOMPARE(secondQuery.queryItemValue(QStringLiteral("page")), QStringLiteral("2"));
    QCOMPARE(secondQuery.queryItemValue(QStringLiteral("perPage")), QStringLiteral("50"));
    QCOMPARE(secondQuery.queryItemValue(QStringLiteral("sort"), QUrl::FullyDecoded),
             QStringLiteral("+date,+id"));
    QCOMPARE(secondQuery.queryItemValue(QStringLiteral("filter"), QUrl::FullyDecoded),
             QStringLiteral("trip=\"trip-escape\""));
}

void TstDayIdentityDescriptor::aReadWhileReadyMakesNoExtraRequest()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptHappyPath(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));
    const int settled = fake.calls().size();

    channel.ensureIdentity();
    channel.ensureIdentity();
    QCOMPARE(fake.calls().size(), settled);
    QCOMPARE(channel.identityState(), QStringLiteral("ready"));
}

void TstDayIdentityDescriptor::aSecondRefreshWhileOneIsInFlightMakesOneRequest()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHappyPath(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.refresh();
    channel.refresh();
    channel.ensureIdentity();
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);

    fake.deliverAll();
    fake.deliverAll();
    fake.deliverAll();
    fake.deliverAll(); // segment list (K-12)
    QCOMPARE(channel.identityState(), QStringLiteral("ready"));

    // refresh() forces a list even when the channel is already ready.
    channel.refresh();
    QCOMPARE(fake.count(QStringLiteral("GET"), kTripsPath), 2);
}

void TstDayIdentityDescriptor::liveDateOverrideWinsOverTheStoredLiveDate()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path()); // stores liveDate 2026-09-28

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptHappyPath(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.setLiveDateOverride(QDate(2026, 10, 4));
    channel.ensureIdentity();
    QCOMPARE(channel.identitySnapshot().liveDate, QDate(2026, 10, 4));

    fake.deliverAll();
    fake.deliverAll();
    fake.deliverAll();
    fake.deliverAll(); // segment list (K-12)
    QCOMPARE(channel.identitySnapshot().liveDate, QDate(2026, 10, 4));
}

void TstDayIdentityDescriptor::authFailKeepsLastGoodAndReportsFailed()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401, QByteArrayLiteral("{}"));

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityLastError(), QStringLiteral("login failed"));
    QCOMPARE(channel.identitySnapshot().days.size(), 17);
    QVERIFY(channel.identityIsLastGood());
    QCOMPARE(fake.count(QStringLiteral("GET"), kTripsPath), 0);
}

void TstDayIdentityDescriptor::statusZeroKeepsTheOverlayAndReportsOffline()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    FakeArtworkTransport fake;
    scriptStatusZero(fake, QStringLiteral("POST"), kAuthPath);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("offline"));
    QCOMPARE(channel.identityLastError(), QStringLiteral("login failed"));
    QCOMPARE(channel.identitySnapshot().days.size(), 17);
}

void TstDayIdentityDescriptor::tripIdMissMakesNoDaysGet_data()
{
    QTest::addColumn<int>("status");
    QTest::addColumn<QByteArray>("body");
    QTest::addColumn<QString>("state");

    QTest::newRow("404") << 404 << QByteArrayLiteral("{}") << QStringLiteral("failed");
    QTest::newRow("403") << 403 << QByteArrayLiteral("{}") << QStringLiteral("failed");
    QTest::newRow("200 empty record")
        << 200 << QByteArrayLiteral("{}") << QStringLiteral("failed");
    QTest::newRow("status 0") << 0 << QByteArray() << QStringLiteral("offline");
}

void TstDayIdentityDescriptor::tripIdMissMakesNoDaysGet()
{
    QFETCH(int, status);
    QFETCH(QByteArray, body);
    QFETCH(QString, state);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripPath, status, body);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(escapeDayItems()));
    TpSegmentScript::scriptNone(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.setTripId(QStringLiteral("trip-escape"));
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), state);

    QCOMPARE(channel.identityLastError(), QStringLiteral("trip lookup failed"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
    QCOMPARE(channel.identitySnapshot().days.size(), 17);
    QVERIFY(channel.identityIsLastGood());
}

void TstDayIdentityDescriptor::tripLookupFailuresKeepLastGood_data()
{
    QTest::addColumn<int>("status");
    QTest::addColumn<QByteArray>("body");
    QTest::addColumn<QString>("state");
    QTest::addColumn<QString>("error");

    QJsonArray none;
    QJsonObject other = escapeTripJson();
    other.insert(QStringLiteral("id"), QStringLiteral("trip-other"));
    QJsonArray many;
    many.append(other);
    many.append(escapeTripJson());

    QTest::newRow("zero trips")
        << 200 << listBody(none) << QStringLiteral("failed") << QStringLiteral("no trip");
    QTest::newRow("many trips, no reservation")
        << 200 << listBody(many) << QStringLiteral("failed") << QStringLiteral("no trip");
    QTest::newRow("403 on the list")
        << 403 << QByteArrayLiteral("{}") << QStringLiteral("failed")
        << QStringLiteral("trip lookup failed");
    QTest::newRow("status 0 on the list")
        << 0 << QByteArray() << QStringLiteral("offline")
        << QStringLiteral("trip lookup failed");
}

void TstDayIdentityDescriptor::tripLookupFailuresKeepLastGood()
{
    QFETCH(int, status);
    QFETCH(QByteArray, body);
    QFETCH(QString, state);
    QFETCH(QString, error);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, status, body);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(escapeDayItems()));
    TpSegmentScript::scriptNone(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), state);
    QCOMPARE(channel.identityLastError(), error);
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
    QCOMPARE(channel.identitySnapshot().days.size(), 17);
}

void TstDayIdentityDescriptor::dayListFailuresKeepLastGood_data()
{
    QTest::addColumn<int>("status");
    QTest::addColumn<QByteArray>("body");
    QTest::addColumn<QString>("state");

    QTest::newRow("403") << 403 << QByteArrayLiteral("{}") << QStringLiteral("failed");
    QTest::newRow("status 0") << 0 << QByteArray() << QStringLiteral("offline");
}

void TstDayIdentityDescriptor::dayListFailuresKeepLastGood()
{
    QFETCH(int, status);
    QFETCH(QByteArray, body);
    QFETCH(QString, state);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    QJsonArray trips;
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, tripListBody(trips));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, status, body);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), state);
    QCOMPARE(channel.identityLastError(), QStringLiteral("day list failed"));
    QCOMPARE(channel.identitySnapshot().days.size(), 17);
}

void TstDayIdentityDescriptor::segmentListFailuresKeepLastGood_data()
{
    QTest::addColumn<int>("status");
    QTest::addColumn<QByteArray>("body");
    QTest::addColumn<QString>("state");

    QTest::newRow("403") << 403 << QByteArrayLiteral("{}") << QStringLiteral("failed");
    QTest::newRow("status 0") << 0 << QByteArray() << QStringLiteral("offline");
}

void TstDayIdentityDescriptor::segmentListFailuresKeepLastGood()
{
    // D5. Degrading to "no segments" would resolve every vehicle name to empty
    // and then write that over a good last-good file - the same blanking the
    // empty-days guard exists to stop, one collection along.
    QFETCH(int, status);
    QFETCH(QByteArray, body);
    QFETCH(QString, state);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    QJsonArray trips;
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, tripListBody(trips));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(escapeDayItems()));
    scriptReply(fake, QStringLiteral("GET"), TpSegmentScript::path(), status, body);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), state);
    QCOMPARE(channel.identityLastError(), QStringLiteral("segment list failed"));
    QCOMPARE(channel.identitySnapshot().days.size(), 17);
    QVERIFY(channel.identityIsLastGood());
    // The name the last-good file painted is still on the row.
    const DayIdentityRow *halifax = rowFor(channel.identitySnapshot(), kHalifax);
    QVERIFY(halifax != nullptr);
    QCOMPARE(halifax->vehicleName, QStringLiteral("Norwegian Escape"));
}

void TstDayIdentityDescriptor::segmentPagesConcatenateAndTheSecondGetIsPageTwo()
{
    // A trip with more legs than one page must not lose the last of them
    // silently, which is what a single wide request would do (D4).
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    QJsonArray trips;
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, tripListBody(trips));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(escapeDayItems()));

    QJsonArray firstPage;
    firstPage.append(segmentJson(QStringLiteral("seg-sail"), QStringLiteral("sail"),
                                 QStringLiteral("2026-09-26 00:00:00.000Z"),
                                 QStringLiteral("2026-10-11 00:00:00.000Z"),
                                 QStringLiteral("Norwegian Escape")));
    QJsonArray secondPage;
    secondPage.append(segmentJson(QStringLiteral("seg-drive"), QStringLiteral("drive"),
                                  QStringLiteral("2026-10-12 00:00:00.000Z"),
                                  QStringLiteral("2026-10-12 00:00:00.000Z"),
                                  QStringLiteral("Airport transfer")));
    ArtworkReply page1;
    page1.status = 200;
    page1.body = listBody(firstPage, 1, 2);
    ArtworkReply page2;
    page2.status = 200;
    page2.body = listBody(secondPage, 2, 2);
    fake.scriptOnce(QStringLiteral("GET"), TpSegmentScript::path(), page1);
    fake.scriptOnce(QStringLiteral("GET"), TpSegmentScript::path(), page2);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));

    QCOMPARE(fake.count(QStringLiteral("GET"), TpSegmentScript::path()), 2);
    const DayIdentitySnapshot &snapshot = channel.identitySnapshot();
    QCOMPARE(snapshot.segments.size(), 2);
    const DayIdentityRow *halifax = rowFor(snapshot, kHalifax);
    QVERIFY(halifax != nullptr);
    QCOMPARE(halifax->vehicleName, QStringLiteral("Norwegian Escape"));
    const DayIdentityRow *last = rowFor(snapshot, QDate(2026, 10, 12));
    QVERIFY(last != nullptr);
    QCOMPARE(last->vehicleName, QStringLiteral("Airport transfer"));

    const QUrlQuery query = queryOf(fake.calls().last().url);
    QCOMPARE(query.queryItemValue(QStringLiteral("page")), QStringLiteral("2"));
    QCOMPARE(query.queryItemValue(QStringLiteral("sort"), QUrl::FullyDecoded),
             QStringLiteral("+start,+id"));
    QCOMPARE(query.queryItemValue(QStringLiteral("filter"), QUrl::FullyDecoded),
             QStringLiteral("trip=\"trip-escape\""));
}

void TstDayIdentityDescriptor::emptyDaysAfterTwoHundredDoesNotOverwriteLastGood()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    QJsonArray trips;
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, tripListBody(trips));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(QJsonArray()));
    TpSegmentScript::scriptNone(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityLastError(), QStringLiteral("empty days"));
    QCOMPARE(channel.identitySnapshot().days.size(), 17);

    DayIdentitySnapshot fromDisk;
    QVERIFY(DayIdentityCache(dir.path()).read(&fromDisk));
    QCOMPARE(fromDisk.days.size(), 17);
}

void TstDayIdentityDescriptor::everyRowUnusableIsAnEmptyCalendar()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    QJsonArray trips;
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, tripListBody(trips));
    QJsonArray junk;
    junk.append(dayJson(QStringLiteral("day-x"), QStringLiteral("not-a-date"),
                        QStringLiteral("port"), QStringLiteral("Halifax"),
                        QStringLiteral("Canada")));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(junk));
    TpSegmentScript::scriptNone(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityLastError(), QStringLiteral("empty days"));
    QVERIFY(channel.identitySnapshot().days.isEmpty());
    QVERIFY(!QFile::exists(DayIdentityCache(dir.path()).filePath()));
}

void TstDayIdentityDescriptor::anEmptyCacheRootNeitherReadsNorWritesAFile()
{
    // No configured root is a miss, never the working directory.
    const QString stray = QDir::current().filePath(QStringLiteral("trip_calendar.json"));
    QVERIFY(!QFile::exists(stray));

    FakeArtworkTransport fake;
    scriptHappyPath(fake);
    AssetChannel channel(fake, kDayIdentityDescriptor);
    channel.setBaseUrl(kHost);
    channel.setPassword(QStringLiteral("secret"));
    channel.setLiveDateOverride(kHalifax);
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("ready"));

    QCOMPARE(channel.identitySnapshot().days.size(), 17);
    QVERIFY(!channel.identityIsLastGood());
    QVERIFY(!QFile::exists(stray));
}

void TstDayIdentityDescriptor::bothPagedIdentityListsSortOnATotalOrder()
{
    // `days.date` carries no unique index and `segments.start` is an OPTIONAL
    // column, so a trip can hold several rows that tie on the sort key. A pager
    // asks the server for the same ordering twice, once per page; when the
    // ordering is not total the server is free to answer the tie differently
    // each time, and a row that moves across the page boundary is fetched twice
    // or not at all. Not at all is the one that matters: a segment silently
    // missing is a day that silently names no vehicle, which is the whole of
    // K-12. `host/tests/schema/comparator_fields.test.js` already holds every
    // server-side comparator to an `id` final key; this is that same rule at
    // the wire, where the client is the one asking for the order.
    const QUrl days = kDayIdentityDescriptor.identity.listUrl(
        QUrl(kHost), QStringLiteral("trip-escape"), 1);
    QCOMPARE(queryOf(days).queryItemValue(QStringLiteral("sort"), QUrl::FullyDecoded),
             QStringLiteral("+date,+id"));

    const QUrl segments = kDayIdentityDescriptor.identity.segmentListUrl(
        QUrl(kHost), QStringLiteral("trip-escape"), 1);
    QCOMPARE(segments.path(), TpSegmentScript::path());
    const QUrlQuery segmentQuery = queryOf(segments);
    QCOMPARE(segmentQuery.queryItemValue(QStringLiteral("sort"), QUrl::FullyDecoded),
             QStringLiteral("+start,+id"));
    QCOMPARE(segmentQuery.queryItemValue(QStringLiteral("filter"), QUrl::FullyDecoded),
             QStringLiteral("trip=\"trip-escape\""));
    QCOMPARE(segmentQuery.queryItemValue(QStringLiteral("perPage")), QStringLiteral("50"));
    QCOMPARE(segmentQuery.queryItemValue(QStringLiteral("page")), QStringLiteral("1"));
}

void TstDayIdentityDescriptor::aHalfWiredIdentityDescriptorFailsByNameAndMakesNoRequest()
{
    // The identity path is gated on `listUrl` alone, which was safe while the
    // ops were written all-or-nothing. K-12 added an eighth slot, and a
    // descriptor that fills seven of eight now reaches a null function pointer
    // at the moment the request is made - a crash naming neither the descriptor
    // nor the slot. All-or-nothing is the contract, so it is stated once and
    // fails by name.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptHappyPath(fake);

    AssetDescriptor holed = kDayIdentityDescriptor;
    holed.identity.segmentListUrl = nullptr;

    AssetChannel channel(fake, holed);
    configure(channel, dir.path());
    channel.ensureIdentity();
    QCOMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityLastError(), QStringLiteral("identity ops incomplete"));
    QCOMPARE(fake.calls().size(), 0); // it never even logs in

    // The fully wired descriptor is not caught by the same guard.
    AssetChannel good(fake, kDayIdentityDescriptor);
    configure(good, dir.path());
    good.ensureIdentity();
    QTRY_COMPARE(good.identityState(), QStringLiteral("ready"));
}

void TstDayIdentityDescriptor::aHalfWiredIdentityDescriptorFailsRefreshByNameAndMakesNoRequest()
{
    // refresh() is the other caller of the incomplete-ops guard. ensureIdentity()
    // does not reach it, and a refresh must fail by name rather than start a list.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptHappyPath(fake);

    AssetDescriptor holed = kDayIdentityDescriptor;
    holed.identity.segmentListUrl = nullptr;

    AssetChannel channel(fake, holed);
    configure(channel, dir.path());
    channel.refresh();
    QCOMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityLastError(), QStringLiteral("identity ops incomplete"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstDayIdentityDescriptor::aTwoHundredThatIsNotAListPageFailsTheSegmentWalk_data()
{
    QTest::addColumn<QByteArray>("body");

    // Every one of these is a 200 whose body is not a PocketBase list page. The
    // pager used to reach them through `value("items").toArray()`, which
    // answers an EMPTY array for all three - and an empty segment list is a
    // legitimate answer (a trip really can list no legs), so nothing
    // downstream can tell this apart. The result is every vehicle name
    // resolved to empty and then written over a good last-good file, which is
    // verbatim what this walk's own comment says it refuses to do.
    QTest::newRow("no items key") << QByteArrayLiteral("{\"totalPages\":1}");
    QTest::newRow("items is not an array")
        << QByteArrayLiteral("{\"totalPages\":1,\"items\":{}}");
    QTest::newRow("no totalPages") << QByteArrayLiteral("{\"items\":[]}");
    QTest::newRow("not an object at all") << QByteArrayLiteral("[]");
    // The realistic shape: a proxy or captive portal answering 200 with HTML.
    QTest::newRow("html") << QByteArrayLiteral("<html>sign in</html>");
}

void TstDayIdentityDescriptor::aTwoHundredThatIsNotAListPageFailsTheSegmentWalk()
{
    QFETCH(QByteArray, body);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    QJsonArray trips;
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, tripListBody(trips));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(escapeDayItems()));
    scriptReply(fake, QStringLiteral("GET"), TpSegmentScript::path(), 200, body);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityLastError(), QStringLiteral("segment list failed"));
    QCOMPARE(channel.identitySnapshot().days.size(), 17);
    QVERIFY(channel.identityIsLastGood());
    const DayIdentityRow *halifax = rowFor(channel.identitySnapshot(), kHalifax);
    QVERIFY(halifax != nullptr);
    QCOMPARE(halifax->vehicleName, QStringLiteral("Norwegian Escape"));

    // An answered EMPTY page is still a hit: the trip lists no legs, every day
    // names no vehicle, and the refresh is ready. The guard above is about the
    // shape of the envelope, never about the number of rows in it.
    FakeArtworkTransport empty;
    scriptAuthOk(empty);
    scriptReply(empty, QStringLiteral("GET"), kTripsPath, 200, tripListBody(trips));
    scriptReply(empty, QStringLiteral("GET"), kDaysPath, 200, listBody(escapeDayItems()));
    scriptReply(empty, QStringLiteral("GET"), TpSegmentScript::path(), 200,
                listBody(QJsonArray()));
    QTemporaryDir emptyDir;
    QVERIFY(emptyDir.isValid());
    AssetChannel none(empty, kDayIdentityDescriptor);
    configure(none, emptyDir.path());
    none.ensureIdentity();
    QTRY_COMPARE(none.identityState(), QStringLiteral("ready"));
    QCOMPARE(none.identitySnapshot().segments.size(), 0);
    const DayIdentityRow *unnamed = rowFor(none.identitySnapshot(), kHalifax);
    QVERIFY(unnamed != nullptr);
    QVERIFY(unnamed->vehicleName.isEmpty());
}

void TstDayIdentityDescriptor::aTwoHundredThatIsNotAListPageFailsTheDayWalkMidPage()
{
    // The same coercion on the days walk, and worse: page 1 announces two
    // pages, page 2 comes back a 200 that is not a list page, and the walk
    // ends with HALF the calendar - non-empty, so the empty-days guard never
    // fires and the truncated calendar is written over the good file. A day
    // that is simply gone is a day the pager can never be asked about again.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path());

    const QJsonArray all = escapeDayItems();
    QJsonArray firstPage;
    for (int i = 0; i < 9; ++i)
        firstPage.append(all.at(i));

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    QJsonArray trips;
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, tripListBody(trips));
    ArtworkReply page1;
    page1.status = 200;
    page1.body = listBody(firstPage, 1, 2);
    ArtworkReply page2;
    page2.status = 200;
    page2.body = QByteArrayLiteral("{\"message\":\"try again\"}");
    fake.scriptOnce(QStringLiteral("GET"), kDaysPath, page1);
    fake.scriptOnce(QStringLiteral("GET"), kDaysPath, page2);
    TpSegmentScript::scriptEscapeSail(fake);

    AssetChannel channel(fake, kDayIdentityDescriptor);
    configure(channel, dir.path());
    channel.ensureIdentity();
    QTRY_COMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityLastError(), QStringLiteral("day list failed"));
    // The whole 17-day calendar is still painted, from the file.
    QCOMPARE(channel.identitySnapshot().days.size(), 17);
    QVERIFY(channel.identityIsLastGood());
    // The walk stopped: it never went on to ask for the segments.
    QCOMPARE(fake.count(QStringLiteral("GET"), TpSegmentScript::path()), 0);
}

void TstDayIdentityDescriptor::neitherNewTestBinaryLinksTheNetworkModule()
{
    QFile lists(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(QStringLiteral("host/tests/CMakeLists.txt")));
    QVERIFY(lists.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString text = QString::fromUtf8(lists.readAll());
    lists.close();

    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        if (!line.contains(QStringLiteral("tst_day_identity_descriptor"))
            && !line.contains(QStringLiteral("tst_day_trip_repository"))) {
            continue;
        }
        QVERIFY2(!line.contains(QStringLiteral("Qt6::Network")), qPrintable(line));
        QVERIFY2(!line.contains(QStringLiteral("TripPlannerNetwork")), qPrintable(line));
    }
    QVERIFY(text.contains(QStringLiteral("tp_add_cpp_test(tst_day_identity_descriptor")));
    QVERIFY(text.contains(QStringLiteral("tp_add_cpp_test(tst_day_trip_repository")));
}

QTEST_MAIN(TstDayIdentityDescriptor)
#include "tst_day_identity_descriptor.moc"
