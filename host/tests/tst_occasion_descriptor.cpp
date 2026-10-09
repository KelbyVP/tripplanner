// Brief 11 seam 2: the occasion descriptor run by AssetChannel, and the
// repository that serves its rows. Fake transport only. No Network module on
// this binary (K20).
//
// What this seam has to prove:
//   K2   occasions are a DESCRIPTOR VALUE. There is no OccasionChannel class,
//        and the three older descriptors keep a null occasion slot.
//   K4   a transport failure and a 200 carrying zero items are different
//        answers. The first keeps the painted rows; the second clears them.
//   K8   no day lookup by date exists, and an empty day id makes no request.
//   K13  the cache paints first, the request runs second, and neither the
//        first paint nor the read call waits on the network.
//   K16  the store is keyed by date, holds RAW server items, and is remapped
//        on every load.
#include "TpNoModalDialogs.h"
#include "TpSegmentScript.h"

#include <QtTest>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>

#include <kvp/core/atomicfile.h>
#include <QUrlQuery>

#include "AssetChannel.h"
#include "AssetDescriptor.h"
#include "DayIdentityDescriptor.h"
#include "DayTripRepository.h"
#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "OccasionDescriptor.h"
#include "TripData.h"
#include "fake/FakeArtworkTransport.h"

class TstOccasionDescriptor : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void descriptorIsAValueNotAChannelClass();
    void listUrlFiltersTheDayAndAsksForFifty();
    void listUrlEscapesAQuoteInTheDayId();

    void idleWithoutUrlOrPasswordMakesNoRequestAndNoCacheRead();
    void anInvalidVisibleDateMakesNoRequest();
    void anEmptyDayIdMakesNoRequestAtAll();
    void anotherDescriptorHasNoDiarySoEnsureOccasionsIsANoop();

    void aReadReturnsBeforeTheFakeTransportReplies();
    void lastGoodPaintsBeforeTheNetworkAnswers();
    void sixSeedRowsLandReadyAndTheFileIsWritten();
    void authFailuresKeepLastGood_data();
    void authFailuresKeepLastGood();
    void listFailuresKeepLastGood_data();
    void listFailuresKeepLastGood();
    void anEmptyTwoHundredClearsTheDateAndRewritesTheFile();
    void anEmptyTwoHundredWithNoLastGoodIsEmptyNotChecking();
    void aStoredEmptyDayStaysEmptyAndNeverFallsBackToStaleRows();
    void aSecondEnsureForTheSameDayListsOnce();
    void aNewVisibleDayDropsTheRowsOfTheOldOne();
    void theChannelPaintsOneRedRowOnASeededPortDay();
    void aDayWithNoAllAboardStillPaintsOneRedRow();
    void aCorrectedAllAboardOnTheSameDayIsANewDay();
    void aReplyForADayTheUserHasLeftNeverPaintsOrPoisonsTheStore();
    void anAuthReplyForADayTheUserHasLeftFetchesTheNewDay();
    void aFailedListForADayTheUserHasLeftDoesNotFailTheNewDay();
    void aStoredEntryFromAnotherDayIdIsAMiss();

    void theCacheRoundTripsRawItemsAndRemapsOnLoad();
    void aBlockedCommitLeavesThePreviousDayIntact();
    void aMissingCorruptOrForeignCacheIsAMiss();
    void anEmptyCacheRootNeitherReadsNorWritesAFile();
    void anUnwritableStoreFailsAndSaysSo();

    void repositoryWithNoDiaryChannelServesTheFixture();
    void repositoryServesTheFixtureWhileTheChannelIsIdle();
    void repositoryServesLiveRowsAndTagsTheSourceLive();
    void repositoryPaintsTheHonestEmptyDayNotStaleFixtureRows();
    void repositoryKeepsLastGoodRowsWhenTheListFails();
    void repositoryEmitsChangedWhenTheListLands();

    void thisTestBinaryLinksNoNetworkModule();

private:
    FixtureTrip *m_trip{nullptr};
};

namespace {

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kOccasionsPath = QStringLiteral("/api/collections/occasions/records");
const QString kTripsPath = QStringLiteral("/api/collections/trips/records");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");
const QString kHost = QStringLiteral("http://occasion-diary.test");

const QDate kHalifax(2026, 9, 28);
const QString kHalifaxKey = QStringLiteral("2026-09-28");
const QString kDayId = QStringLiteral("day-03");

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

void scriptStatus(FakeArtworkTransport &fake, const QString &method, const QString &path,
                  int status)
{
    ArtworkReply reply;
    reply.status = status;
    reply.error = QStringLiteral("host unreachable");
    fake.script(method, path, reply);
}

void scriptAuthOk(FakeArtworkTransport &fake)
{
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}"));
}

/// The all-aboard `ashoreDefFor` seeds on every Escape port day. K10's
/// discriminator between the two `transit` rows a port day carries.
const QString kAllAboard = QStringLiteral("16:30");

QJsonObject occasionJson(const QString &id, const QString &start, const QString &label,
                         const QString &kind, const QString &dressCode,
                         const QString &eyebrow = QString(),
                         const QString &detail = QString(),
                         const QString &end = QString())
{
    QJsonObject row;
    row.insert(QStringLiteral("id"), id);
    row.insert(QStringLiteral("day"), kDayId);
    row.insert(QStringLiteral("label"), label);
    row.insert(QStringLiteral("kind"), kind);
    row.insert(QStringLiteral("start"), start);
    row.insert(QStringLiteral("end"), end);
    row.insert(QStringLiteral("dress_code"), dressCode);
    row.insert(QStringLiteral("eyebrow"), eyebrow);
    row.insert(QStringLiteral("detail"), detail);
    return row;
}

/// The Brief 05 port template, six rows, in the arbitrary order a list may hold.
QJsonArray portTemplateItems()
{
    QJsonArray items;
    items.append(occasionJson(QStringLiteral("o-dinner"), QStringLiteral("18:30"),
                              QStringLiteral("Dinner onboard"), QStringLiteral("dinner"),
                              QStringLiteral("smart casual")));
    // The two `transit` rows of a seeded port day. They share the kind and
    // differ only in their end, so K10's discriminator is the end (16:30).
    items.append(occasionJson(QStringLiteral("o-return"), QStringLiteral("15:00"),
                              QStringLiteral("Return to ship"), QStringLiteral("transit"),
                              QStringLiteral("casual"), QString(), QString(),
                              QStringLiteral("16:30")));
    items.append(occasionJson(QStringLiteral("o-ashore"), QStringLiteral("08:00"),
                              QStringLiteral("Ashore / tender"), QStringLiteral("transit"),
                              QStringLiteral("casual"), QStringLiteral("TENDER PORT"),
                              QStringLiteral("Tender tickets in the theatre."),
                              QStringLiteral("09:00")));
    items.append(occasionJson(QStringLiteral("o-show"), QStringLiteral("20:30"),
                              QStringLiteral("Evening entertainment"),
                              QStringLiteral("show"), QStringLiteral("smart casual")));
    items.append(occasionJson(QStringLiteral("o-excursion"), QStringLiteral("09:00"),
                              QStringLiteral("Port time / excursion"),
                              QStringLiteral("excursion"), QStringLiteral("casual")));
    items.append(occasionJson(QStringLiteral("o-lunch"), QStringLiteral("12:00"),
                              QStringLiteral("Lunch ashore"), QStringLiteral("meal"),
                              QStringLiteral("casual")));
    return items;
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

void configure(AssetChannel &channel, const QString &cacheRoot)
{
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(cacheRoot);
}

QString lastOccasionFilter(const FakeArtworkTransport &fake)
{
    QString filter;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method == QStringLiteral("GET") && call.url.path() == kOccasionsPath)
            filter = QUrlQuery(call.url).queryItemValue(QStringLiteral("filter"),
                                                        QUrl::FullyDecoded);
    }
    return filter;
}

QString cacheFile(const QString &root)
{
    // TDD step 3.5: the diary's last-good is one record per date in the shared
    // store, so the file under the root is the collection's.
    return QDir(root).filePath(QStringLiteral("occasion_days.json"));
}

/// One stored day, read straight off the collection file. The cases below check
/// what is ON DISK, so they go to the file rather than through the store.
QJsonObject cacheRecord(const QString &root, const QString &dateKey)
{
    QFile file(cacheFile(root));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QJsonArray records = QJsonDocument::fromJson(file.readAll())
                                   .object()
                                   .value(QStringLiteral("records"))
                                   .toArray();
    for (const QJsonValue &value : records) {
        const QJsonObject row = value.toObject();
        if (row.value(QStringLiteral("date")).toString() == dateKey)
            return row;
    }
    return {};
}

/// Puts records back in the store's own file shape, bypassing the schema check
/// - some cases below are exactly the records the store would refuse, and a
/// read has to fail closed on each of them however they got there.
bool putRecords(const QString &root, const QJsonArray &records)
{
    QJsonObject body;
    body.insert(QStringLiteral("version"), 1);
    body.insert(QStringLiteral("collection"), QStringLiteral("occasion_days"));
    body.insert(QStringLiteral("records"), records);
    QDir().mkpath(root);
    QFile file(cacheFile(root));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    const QByteArray bytes = QJsonDocument(body).toJson(QJsonDocument::Compact);
    const bool ok = file.write(bytes) == bytes.size();
    file.close();
    return ok;
}

/// Writes last-good through the descriptor's own store, so a test never invents
/// a second on-disk shape (K16).
void writeLastGood(const QString &root, const QJsonArray &items)
{
    const bool ok = kOccasionDescriptor.occasions.cacheWrite(root, kHalifaxKey, kDayId,
                                                             items);
    Q_ASSERT(ok);
    Q_UNUSED(ok);
}

/// K16 again: the diary's store is a NEW ROOT that only shares its file name
/// with the day-identity and caption stores. A test that pointed two channels
/// at one root would have them overwrite each other's last-good.json, which is
/// exactly what the separate subdirectory prevents on a device.
QString daysRoot(const QTemporaryDir &dir)
{
    return QDir(dir.path()).filePath(QStringLiteral("days"));
}

QString diaryRoot(const QTemporaryDir &dir)
{
    return QDir(dir.path()).filePath(QStringLiteral("occasions"));
}

QJsonObject escapeTripJson()
{
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip-escape"));
    trip.insert(QStringLiteral("ship"), QStringLiteral("Norwegian Escape"));
    trip.insert(QStringLiteral("reservation"), QStringLiteral("65851725"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    trip.insert(QStringLiteral("end"), QStringLiteral("2026-10-12"));
    return trip;
}

QJsonObject dayJson(const QString &id, const QString &date, const QString &kind,
                    const QString &port, const QString &country)
{
    QJsonObject day;
    day.insert(QStringLiteral("id"), id);
    day.insert(QStringLiteral("date"), date);
    day.insert(QStringLiteral("kind"), kind);
    day.insert(QStringLiteral("place_name"), port);
    day.insert(QStringLiteral("country"), country);
    day.insert(QStringLiteral("scope"), QStringLiteral("scope-escape"));
    return day;
}

QJsonArray twoDays()
{
    QJsonArray items;
    items.append(dayJson(kDayId, QStringLiteral("2026-09-28"), QStringLiteral("port"),
                         QStringLiteral("Halifax"), QStringLiteral("Canada")));
    items.append(dayJson(QStringLiteral("day-04"), QStringLiteral("2026-09-29"),
                         QStringLiteral("port"), QStringLiteral("Sydney NS"),
                         QStringLiteral("Canada")));
    return items;
}

/// The day-identity half of the wiring, so the repository holds a real day id.
void scriptCalendar(FakeArtworkTransport &fake)
{
    scriptAuthOk(fake);
    QJsonArray trips;
    trips.append(escapeTripJson());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, listBody(trips));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(twoDays()));
    TpSegmentScript::scriptNone(fake);
}

/// How many diary GETs named one particular day id in their filter. Brief 11
/// PR 4 gave the repository a prefetch walk (K23), so the wire now also carries
/// the OTHER dates of the calendar. What K8 pins is that the visible day is
/// listed once, by the day id the repository itself holds - not that the whole
/// process only ever issues one occasion GET.
int listsForDay(const FakeArtworkTransport &fake, const QString &dayId)
{
    int n = 0;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method != QStringLiteral("GET")
            || call.url.path() != kOccasionsPath) {
            continue;
        }
        const QUrlQuery query(call.url.query());
        if (query.queryItemValue(QStringLiteral("filter"), QUrl::FullyDecoded)
                .contains(dayId)) {
            ++n;
        }
    }
    return n;
}

QString clientRoot()
{
    return QStringLiteral(TP_CLIENT_ROOT);
}

} // namespace

void TstOccasionDescriptor::init()
{
    if (!m_trip) {
        m_trip = new FixtureTrip(this);
        QVERIFY(m_trip->load(QStringLiteral(TP_FIXTURE_JSON)));
    }
    QVERIFY(m_trip->selectDate(kHalifax));
}

void TstOccasionDescriptor::descriptorIsAValueNotAChannelClass()
{
    QCOMPARE(QString(kOccasionDescriptor.name), QStringLiteral("occasions"));
    QCOMPARE(QString(kOccasionDescriptor.collection), QStringLiteral("occasions"));
    QVERIFY(kOccasionDescriptor.readOnly); // K1: the client never writes a row
    QVERIFY(!kOccasionDescriptor.binaryPayload);
    QCOMPARE(kOccasionDescriptor.refreshMs, 60000); // K24
    QVERIFY(kOccasionDescriptor.occasions.listUrl != nullptr);
    QVERIFY(kOccasionDescriptor.occasions.map != nullptr);
    QVERIFY(kOccasionDescriptor.occasions.cacheRead != nullptr);
    QVERIFY(kOccasionDescriptor.occasions.cacheWrite != nullptr);
    // K8: there is no day-by-date lookup on this descriptor to fall back to.
    QVERIFY(kOccasionDescriptor.identity.listUrl == nullptr);
    // K2: the older descriptors gained no diary, so one channel class still
    // serves four asset types.
    QVERIFY(kArtworkDescriptor.occasions.listUrl == nullptr);
    QVERIFY(kCaptionDescriptor.occasions.listUrl == nullptr);
    QVERIFY(kDayIdentityDescriptor.occasions.listUrl == nullptr);
}

void TstOccasionDescriptor::listUrlFiltersTheDayAndAsksForFifty()
{
    const QUrl url = kOccasionDescriptor.occasions.listUrl(QUrl(kHost), kDayId);
    QCOMPARE(url.path(), kOccasionsPath);
    const QUrlQuery query(url.query());
    QCOMPARE(query.queryItemValue(QStringLiteral("filter"), QUrl::FullyDecoded),
             QStringLiteral("day = \"day-03\""));
    // Escape's fattest port day is six rows; 50 leaves the default 30 behind.
    QCOMPARE(query.queryItemValue(QStringLiteral("perPage")), QStringLiteral("50"));
    // K8 again: no date clause can select another trip's day.
    QVERIFY(!query.queryItemValue(QStringLiteral("filter"), QUrl::FullyDecoded)
                 .contains(QStringLiteral("date")));
}

void TstOccasionDescriptor::listUrlEscapesAQuoteInTheDayId()
{
    const QUrl url = kOccasionDescriptor.occasions.listUrl(
        QUrl(kHost), QStringLiteral("day\" || id != \""));
    const QUrlQuery query(url.query());
    // The quote is escaped inside one string literal, so the filter never
    // breaks into a second clause.
    QCOMPARE(query.queryItemValue(QStringLiteral("filter"), QUrl::FullyDecoded),
             QStringLiteral("day = \"day\\\" || id != \\\"\""));
}

void TstOccasionDescriptor::idleWithoutUrlOrPasswordMakesNoRequestAndNoCacheRead()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path(), portTemplateItems());

    FakeArtworkTransport fake;
    AssetChannel noUrl(fake, kOccasionDescriptor);
    noUrl.setCacheRoot(dir.path());
    noUrl.setPassword(QStringLiteral("secret"));
    noUrl.setOccasionDay(kHalifax, kDayId, kAllAboard);
    noUrl.ensureOccasions();

    AssetChannel noPassword(fake, kOccasionDescriptor);
    noPassword.setCacheRoot(dir.path());
    noPassword.setBaseUrl(kHost);
    noPassword.setOccasionDay(kHalifax, kDayId, kAllAboard);
    noPassword.ensureOccasions();

    // K13: an idle process never opens last-good, so a leftover file from a
    // configured run cannot reach the diary.
    QCOMPARE(noUrl.occasionState(), QStringLiteral("idle"));
    QCOMPARE(noPassword.occasionState(), QStringLiteral("idle"));
    QVERIFY(noUrl.occasionRows().isEmpty());
    QVERIFY(noPassword.occasionRows().isEmpty());
    QCOMPARE(noUrl.occasionSource(), QStringLiteral("none"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstOccasionDescriptor::anInvalidVisibleDateMakesNoRequest()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path(), portTemplateItems());

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(QDate(), kDayId, kAllAboard);
    channel.ensureOccasions();

    QCOMPARE(channel.occasionState(), QStringLiteral("idle"));
    QVERIFY(channel.occasionRows().isEmpty());
    QCOMPARE(fake.calls().size(), 0);
}

void TstOccasionDescriptor::anEmptyDayIdMakesNoRequestAtAll()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path(), portTemplateItems());

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));
    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, QString(), kAllAboard);
    channel.ensureOccasions();

    // K8: no day lookup by date exists, so a missing day id ends the turn. Not
    // one request goes out - not the list, and not the auth that precedes it.
    QCOMPARE(fake.calls().size(), 0);
    QCOMPARE(channel.occasionState(), QStringLiteral("idle"));
    QVERIFY(channel.occasionRows().isEmpty());
}

void TstOccasionDescriptor::anotherDescriptorHasNoDiarySoEnsureOccasionsIsANoop()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    AssetChannel channel(fake, kArtworkDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();

    QCOMPARE(channel.occasionState(), QStringLiteral("idle"));
    QVERIFY(channel.occasionRows().isEmpty());
    QCOMPARE(fake.calls().size(), 0);
}

void TstOccasionDescriptor::aReadReturnsBeforeTheFakeTransportReplies()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();

    // K13 / I2: the call returned, the reply has not. Nothing blocked a frame.
    QCOMPARE(channel.occasionState(), QStringLiteral("checking"));
    QVERIFY(channel.occasionRows().isEmpty());
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);

    fake.deliverAll(); // auth
    fake.deliverAll(); // list
    QCOMPARE(channel.occasionState(), QStringLiteral("ready"));
    QCOMPARE(channel.occasionRows().size(), 6);
}

void TstOccasionDescriptor::lastGoodPaintsBeforeTheNetworkAnswers()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path(), portTemplateItems());

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();

    // The cache painted six rows before one byte moved.
    QCOMPARE(channel.occasionState(), QStringLiteral("checking"));
    QCOMPARE(channel.occasionRows().size(), 6);
    QCOMPARE(channel.occasionSource(), QStringLiteral("lastGood"));

    fake.deliverAll();
    fake.deliverAll();
    QCOMPARE(channel.occasionState(), QStringLiteral("ready"));
    QCOMPARE(channel.occasionSource(), QStringLiteral("live"));
}

void TstOccasionDescriptor::sixSeedRowsLandReadyAndTheFileIsWritten()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();
    QTRY_COMPARE(channel.occasionState(), QStringLiteral("ready"));

    const QVector<Occasion> rows = channel.occasionRows();
    QCOMPARE(rows.size(), 6);
    // Brief 05 K13 order, through the mapper: start ascending.
    QCOMPARE(rows.at(0).name, QStringLiteral("Ashore / tender"));
    QCOMPARE(rows.at(0).id, QStringLiteral("o-ashore"));
    QCOMPARE(rows.at(0).start, QStringLiteral("08:00")); // K12: raw start kept
    QCOMPARE(rows.at(0).time, QStringLiteral("8:00 AM"));
    QCOMPARE(rows.at(0).dayId, kDayId);
    QCOMPARE(rows.at(0).note, QStringLiteral("casual"));
    QCOMPARE(rows.at(0).eyebrow, QStringLiteral("TENDER PORT"));
    QCOMPARE(rows.at(5).name, QStringLiteral("Evening entertainment"));
    // K10: the red return-to-ship row survives the live swap.
    QCOMPARE(rows.at(3).name, QStringLiteral("All aboard"));
    QVERIFY(rows.at(3).critical);
    QVERIFY(!rows.at(5).critical);
    QCOMPARE(channel.occasionSource(), QStringLiteral("live"));
    QVERIFY(channel.occasionLastError().isEmpty());

    // K16: the record holds the RAW server items under the date key, never the
    // mapped prose, and carries the mapper version that wrote it.
    const QJsonObject entry = cacheRecord(dir.path(), kHalifaxKey);
    QCOMPARE(entry.value(QStringLiteral("mapper_version")).toInt(), 1);
    QCOMPARE(entry.value(QStringLiteral("day_id")).toString(), kDayId);
    QCOMPARE(entry.value(QStringLiteral("items")).toArray().size(), 6);
    QCOMPARE(entry.value(QStringLiteral("items")).toArray().at(0).toObject()
                 .value(QStringLiteral("label")).toString(),
             QStringLiteral("Dinner onboard"));
}

void TstOccasionDescriptor::authFailuresKeepLastGood_data()
{
    QTest::addColumn<int>("status");
    QTest::addColumn<QString>("state");
    QTest::newRow("unreachable") << 0 << QStringLiteral("offline");
    QTest::newRow("rejected") << 401 << QStringLiteral("failed");
}

void TstOccasionDescriptor::authFailuresKeepLastGood()
{
    QFETCH(int, status);
    QFETCH(QString, state);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path(), portTemplateItems());

    FakeArtworkTransport fake;
    scriptStatus(fake, QStringLiteral("POST"), kAuthPath, status);
    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();
    QTRY_COMPARE(channel.occasionState(), state);

    // K4 case 1: a failure never blanks the diary, and the chip has something
    // to say.
    QCOMPARE(channel.occasionRows().size(), 6);
    QCOMPARE(channel.occasionSource(), QStringLiteral("lastGood"));
    QVERIFY(!channel.occasionLastError().isEmpty());
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);
}

void TstOccasionDescriptor::listFailuresKeepLastGood_data()
{
    QTest::addColumn<int>("status");
    QTest::addColumn<QString>("state");
    QTest::newRow("unreachable") << 0 << QStringLiteral("offline");
    QTest::newRow("server error") << 500 << QStringLiteral("failed");
}

void TstOccasionDescriptor::listFailuresKeepLastGood()
{
    QFETCH(int, status);
    QFETCH(QString, state);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path(), portTemplateItems());

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptStatus(fake, QStringLiteral("GET"), kOccasionsPath, status);
    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();
    QTRY_COMPARE(channel.occasionState(), state);

    QCOMPARE(channel.occasionRows().size(), 6);
    QCOMPARE(channel.occasionSource(), QStringLiteral("lastGood"));
    QVERIFY(!channel.occasionLastError().isEmpty());
    // The record still holds the six rows: a failure writes nothing.
    QCOMPARE(cacheRecord(dir.path(), kHalifaxKey)
                 .value(QStringLiteral("items")).toArray().size(),
             6);
}

void TstOccasionDescriptor::anEmptyTwoHundredClearsTheDateAndRewritesTheFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path(), portTemplateItems());

    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(QJsonArray()));
    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();
    QTRY_COMPARE(channel.occasionState(), QStringLiteral("empty"));

    // K4 case 2: the server answered, and the answer is "no rows". A curator
    // who deleted a cancelled excursion sees it leave the phone.
    QVERIFY(channel.occasionRows().isEmpty());
    QCOMPARE(channel.occasionSource(), QStringLiteral("empty"));
    QVERIFY(channel.occasionLastError().isEmpty());
    QCOMPARE(cacheRecord(dir.path(), kHalifaxKey)
                 .value(QStringLiteral("items")).toArray().size(),
             0);
}

void TstOccasionDescriptor::anEmptyTwoHundredWithNoLastGoodIsEmptyNotChecking()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(QJsonArray()));
    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();

    // Never stay checking: a state the chip cannot resolve is a hang.
    QTRY_COMPARE(channel.occasionState(), QStringLiteral("empty"));
    QVERIFY(channel.occasionRows().isEmpty());
}

void TstOccasionDescriptor::aStoredEmptyDayStaysEmptyAndNeverFallsBackToStaleRows()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(dir.path(), QJsonArray()); // yesterday's honest empty answer

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();

    // A stored empty list is a cache HIT, not a miss: the day is known to have
    // no rows, so the source is last-good and the diary must not refill.
    QCOMPARE(channel.occasionSource(), QStringLiteral("lastGood"));
    QVERIFY(channel.occasionRows().isEmpty());
}

void TstOccasionDescriptor::aSecondEnsureForTheSameDayListsOnce()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();
    channel.ensureOccasions(); // a second paint is not a second list
    QTRY_COMPARE(channel.occasionState(), QStringLiteral("ready"));
    channel.ensureOccasions();
    QCoreApplication::processEvents();

    // K24: the re-list belongs to the refresh timer, not to a repaint.
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
}

void TstOccasionDescriptor::aNewVisibleDayDropsTheRowsOfTheOldOne()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();
    QTRY_COMPARE(channel.occasionRows().size(), 6);

    // K5 / Brief 10 K14: Halifax rows must never paint under another date.
    channel.setOccasionDay(QDate(2026, 9, 29), QStringLiteral("day-04"), kAllAboard);
    QVERIFY(channel.occasionRows().isEmpty());
    QCOMPARE(channel.occasionSource(), QStringLiteral("none"));
    QCOMPARE(channel.occasionState(), QStringLiteral("idle"));
}

void TstOccasionDescriptor::theChannelPaintsOneRedRowOnASeededPortDay()
{
    // K10 end to end, through the descriptor's map pointer. Brief 05 gives the
    // ashore row and the return row the same kind `transit`, so the day's
    // all_aboard is what decides which of the two is red - and it decides on
    // the END of the window (15:00-16:30), not the start.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();
    QTRY_COMPARE(channel.occasionState(), QStringLiteral("ready"));

    const QVector<Occasion> rows = channel.occasionRows();
    QCOMPARE(rows.size(), 6);
    int red = 0;
    for (const Occasion &row : rows) {
        if (row.critical)
            ++red;
    }
    QCOMPARE(red, 1);
    QCOMPARE(rows.at(3).name, QStringLiteral("All aboard"));
    QVERIFY(rows.at(3).critical);
    QCOMPARE(rows.at(0).name, QStringLiteral("Ashore / tender"));
    QVERIFY(!rows.at(0).critical);
}

void TstOccasionDescriptor::aDayWithNoAllAboardStillPaintsOneRedRow()
{
    // The fallback leg on the wire path, and the shape production wears until
    // migration 013 reaches :8091 and the timeline seed re-runs: the days rows
    // carry no all_aboard at all. The day still has a gangway to cross, so the
    // LAST transit row is red - never both, and never the 08:00 ashore leg.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, QString());
    channel.ensureOccasions();
    QTRY_COMPARE(channel.occasionState(), QStringLiteral("ready"));

    const QVector<Occasion> rows = channel.occasionRows();
    QCOMPARE(rows.size(), 6);
    int red = 0;
    for (const Occasion &row : rows) {
        if (row.critical)
            ++red;
    }
    QCOMPARE(red, 1);
    QCOMPARE(rows.at(3).name, QStringLiteral("Return to ship"));
    QVERIFY(rows.at(3).critical);
    QVERIFY(!rows.at(0).critical);
}

void TstOccasionDescriptor::aReplyForADayTheUserHasLeftNeverPaintsOrPoisonsTheStore()
{
    // The day flips while its list is in flight. setOccasionDay clears the
    // painted rows but cancels nothing, and ensureOccasions for the NEW day
    // early-returns on the in-flight flag - so without a guard the old day's
    // reply lands, is stored under the NEW day's date key, is mapped with the
    // NEW day's id stamped over every row, and paints Halifax's excursions
    // under Sydney. The poisoned entry then serves as Sydney's last-good across
    // restarts, because the store's day_id is never checked on read.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();
    fake.deliverAll(); // auth for Halifax; the list is now in flight

    const QDate sydney(2026, 9, 29);
    const QString sydneyKey = QStringLiteral("2026-09-29");
    const QString sydneyId = QStringLiteral("day-04");
    channel.setOccasionDay(sydney, sydneyId, QStringLiteral("15:00"));
    channel.ensureOccasions();

    fake.deliverAll(); // Halifax's list reply arrives under Sydney
    QVERIFY2(channel.occasionRows().isEmpty(),
             "the old day's rows painted under the new day");

    // Halifax's own date keeps its rows: they are that day's truth, and its
    // next visit is a cache hit rather than a second GET.
    const QJsonObject halifax = cacheRecord(dir.path(), kHalifaxKey);
    QVERIFY(!halifax.isEmpty());
    QCOMPARE(halifax.value(QStringLiteral("day_id")).toString(), kDayId);
    QCOMPARE(halifax.value(QStringLiteral("items")).toArray().size(), 6);
    QVERIFY2(cacheRecord(dir.path(), sydneyKey).isEmpty(),
             "Halifax's rows were written under Sydney's date key");

    // The guard also releases the flag, so Sydney - refused its own request at
    // the in-flight check - is actually fetched instead of staying blank.
    fake.deliverAll(); // Sydney auth
    fake.deliverAll(); // Sydney list
    QTRY_COMPARE(channel.occasionState(), QStringLiteral("ready"));
    QCOMPARE(channel.occasionRows().size(), 6);
    QCOMPARE(cacheRecord(dir.path(), sydneyKey).value(QStringLiteral("day_id")).toString(),
             sydneyId);
}

void TstOccasionDescriptor::anAuthReplyForADayTheUserHasLeftFetchesTheNewDay()
{
    // The day flips while the login is still in flight. The auth reply belongs
    // to Halifax, so it must not list Halifax, and it must release the flag so
    // Sydney - refused its own ensure - is the day that is listed.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();

    const QDate sydney(2026, 9, 29);
    const QString sydneyKey = QStringLiteral("2026-09-29");
    const QString sydneyId = QStringLiteral("day-04");
    channel.setOccasionDay(sydney, sydneyId, QStringLiteral("15:00"));
    channel.ensureOccasions();
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);

    fake.deliverAll(); // Halifax's auth arrives under Sydney
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
    const QString filter = lastOccasionFilter(fake);
    QVERIFY2(filter.contains(sydneyId), qPrintable(filter));
    QVERIFY2(!filter.contains(kDayId), qPrintable(filter));
    QCOMPARE(channel.occasionState(), QStringLiteral("checking"));
    QVERIFY(cacheRecord(dir.path(), kHalifaxKey).isEmpty());

    fake.deliverAll(); // Sydney's list
    QTRY_COMPARE(channel.occasionState(), QStringLiteral("ready"));
    QCOMPARE(channel.occasionRows().size(), 6);
    QCOMPARE(cacheRecord(dir.path(), sydneyKey).value(QStringLiteral("day_id")).toString(),
             sydneyId);
    QVERIFY(cacheRecord(dir.path(), kHalifaxKey).isEmpty());
}

void TstOccasionDescriptor::aFailedListForADayTheUserHasLeftDoesNotFailTheNewDay()
{
    // A non-200 for the day the user has left is not a failure of the day they
    // are looking at. The chip must not say "occasion list failed", and the
    // new day still gets its own list.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptAuthOk(fake);
    scriptOnce(fake, QStringLiteral("GET"), kOccasionsPath, 500,
               QByteArrayLiteral("{\"message\":\"no\"}"));
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();
    fake.deliverAll(); // auth; Halifax's list is now in flight

    const QDate sydney(2026, 9, 29);
    const QString sydneyKey = QStringLiteral("2026-09-29");
    const QString sydneyId = QStringLiteral("day-04");
    channel.setOccasionDay(sydney, sydneyId, QStringLiteral("15:00"));
    channel.ensureOccasions();

    fake.deliverAll(); // Halifax's 500 arrives under Sydney
    QCOMPARE(channel.occasionState(), QStringLiteral("checking"));
    QCOMPARE(channel.occasionLastError(), QString());
    QVERIFY(cacheRecord(dir.path(), kHalifaxKey).isEmpty());
    const QString filter = lastOccasionFilter(fake);
    QVERIFY2(filter.contains(sydneyId), qPrintable(filter));

    fake.deliverAll(); // Sydney's list
    QTRY_COMPARE(channel.occasionState(), QStringLiteral("ready"));
    QCOMPARE(channel.occasionLastError(), QString());
    QCOMPARE(channel.occasionRows().size(), 6);
    QCOMPARE(cacheRecord(dir.path(), sydneyKey).value(QStringLiteral("day_id")).toString(),
             sydneyId);
}

void TstOccasionDescriptor::aStoredEntryFromAnotherDayIdIsAMiss()
{
    // Defence in depth for the same class, and the only thing that helps a
    // device whose store was already poisoned by a build without the guard
    // above: an entry filed under this date but recorded against a different
    // day id is not this day's last-good.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(kOccasionDescriptor.occasions.cacheWrite(dir.path(), kHalifaxKey,
                                                     QStringLiteral("day-99"),
                                                     portTemplateItems()));
    QJsonArray items;
    QVERIFY(!kOccasionDescriptor.occasions.cacheRead(dir.path(), kHalifaxKey, kDayId,
                                                     &items));
    QVERIFY(items.isEmpty());
    QVERIFY(kOccasionDescriptor.occasions.cacheRead(dir.path(), kHalifaxKey,
                                                    QStringLiteral("day-99"), &items));
    QCOMPARE(items.size(), 6);
}

void TstOccasionDescriptor::aCorrectedAllAboardOnTheSameDayIsANewDay()
{
    // all_aboard is part of the painted day's identity: a curator who moves it
    // moves the red row. Were the guard keyed on date and id alone, the new
    // value would sit in the member unused until the day changed.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, dir.path());
    channel.setOccasionDay(kHalifax, kDayId, kAllAboard);
    channel.ensureOccasions();
    QTRY_COMPARE(channel.occasionRows().size(), 6);
    QVERIFY(channel.occasionRows().at(3).critical);

    // Same date, same day id, all-aboard moved to the ashore row's end.
    channel.setOccasionDay(kHalifax, kDayId, QStringLiteral("09:00"));
    QVERIFY(channel.occasionRows().isEmpty()); // K5: nothing painted mid-flip
    channel.ensureOccasions();
    QTRY_COMPARE(channel.occasionRows().size(), 6);
    QVERIFY(!channel.occasionRows().at(3).critical);
    QVERIFY(channel.occasionRows().at(0).critical); // Ashore / tender, ends 09:00

    // The identical triple is still a no-op, so a repaint is not a re-list.
    channel.setOccasionDay(kHalifax, kDayId, QStringLiteral("09:00"));
    QCOMPARE(channel.occasionRows().size(), 6);
}

void TstOccasionDescriptor::theCacheRoundTripsRawItemsAndRemapsOnLoad()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(kOccasionDescriptor.occasions.cacheWrite(dir.path(), kHalifaxKey, kDayId,
                                                     portTemplateItems()));
    // A second date lands beside the first, not on top of it.
    QVERIFY(kOccasionDescriptor.occasions.cacheWrite(
        dir.path(), QStringLiteral("2026-09-29"), QStringLiteral("day-04"),
        QJsonArray()));

    QJsonArray items;
    QVERIFY(kOccasionDescriptor.occasions.cacheRead(dir.path(), kHalifaxKey, kDayId, &items));
    QCOMPARE(items.size(), 6);

    QJsonArray sydney;
    QVERIFY(kOccasionDescriptor.occasions.cacheRead(dir.path(),
                                                    QStringLiteral("2026-09-29"),
                                                    QStringLiteral("day-04"), &sydney));
    QVERIFY(sydney.isEmpty());

    // K16: raw items in, remapped on every load, so a mapper change reaches an
    // offline device without a wipe.
    const QVector<Occasion> rows = kOccasionDescriptor.occasions.map(items, kDayId, kAllAboard);
    QCOMPARE(rows.size(), 6);
    QCOMPARE(rows.at(0).name, QStringLiteral("Ashore / tender"));
}

void TstOccasionDescriptor::aMissingCorruptOrForeignCacheIsAMiss()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QJsonArray items;

    // No file at all.
    QVERIFY(!kOccasionDescriptor.occasions.cacheRead(dir.path(), kHalifaxKey, kDayId, &items));

    // A file that is not JSON.
    QFile corrupt(cacheFile(dir.path()));
    QVERIFY(corrupt.open(QIODevice::WriteOnly));
    corrupt.write(QByteArrayLiteral("{not json"));
    corrupt.close();
    QVERIFY(!kOccasionDescriptor.occasions.cacheRead(dir.path(), kHalifaxKey, kDayId, &items));

    // A record written by a future mapper version.
    QJsonObject future;
    future.insert(QStringLiteral("date"), kHalifaxKey);
    future.insert(QStringLiteral("mapper_version"), 99);
    future.insert(QStringLiteral("day_id"), kDayId);
    future.insert(QStringLiteral("items"), portTemplateItems());
    QVERIFY(putRecords(dir.path(), QJsonArray{future}));
    QVERIFY(!kOccasionDescriptor.occasions.cacheRead(dir.path(), kHalifaxKey, kDayId, &items));

    // A date this device has never seen, and an entry with no items array.
    writeLastGood(dir.path(), portTemplateItems());
    QVERIFY(!kOccasionDescriptor.occasions.cacheRead(dir.path(),
                                                     QStringLiteral("2026-10-12"),
                                                     kDayId, &items));
    // A record under this date that is not shaped like one: no version, and
    // then a version with no items array. Both are a miss, never a blank day.
    QJsonObject bent;
    bent.insert(QStringLiteral("date"), kHalifaxKey);
    bent.insert(QStringLiteral("day_id"), kDayId);
    QVERIFY(putRecords(dir.path(), QJsonArray{bent}));
    QVERIFY(!kOccasionDescriptor.occasions.cacheRead(dir.path(), kHalifaxKey, kDayId, &items));

    bent.insert(QStringLiteral("mapper_version"), 1);
    QVERIFY(putRecords(dir.path(), QJsonArray{bent}));
    QVERIFY(!kOccasionDescriptor.occasions.cacheRead(dir.path(), kHalifaxKey, kDayId, &items));
}

void TstOccasionDescriptor::anEmptyCacheRootNeitherReadsNorWritesAFile()
{
    QJsonArray items;
    // An empty root must never fall back to the working directory.
    QVERIFY(!kOccasionDescriptor.occasions.cacheRead(QString(), kHalifaxKey, kDayId,
                                                     &items));
    QVERIFY(!kOccasionDescriptor.occasions.cacheWrite(QString(), kHalifaxKey, kDayId,
                                                      portTemplateItems()));
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(!kOccasionDescriptor.occasions.cacheRead(dir.path(), QString(), kDayId,
                                                     &items));
    QVERIFY(!kOccasionDescriptor.occasions.cacheWrite(dir.path(), QString(), kDayId,
                                                      portTemplateItems()));
    QVERIFY(!QFile::exists(cacheFile(dir.path())));
}

void TstOccasionDescriptor::anUnwritableStoreFailsAndSaysSo()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // A root whose parent is a file cannot be created, so the write reports the
    // failure instead of pretending the day was stored.
    const QString blocked = QDir(dir.path()).filePath(QStringLiteral("wall"));
    QFile wall(blocked);
    QVERIFY(wall.open(QIODevice::WriteOnly));
    wall.write(QByteArrayLiteral("not a directory"));
    wall.close();
    QVERIFY(!kOccasionDescriptor.occasions.cacheWrite(
        QDir(blocked).filePath(QStringLiteral("under")), kHalifaxKey, kDayId,
        portTemplateItems()));

    // A directory sitting where the collection file belongs: the root opens,
    // the file does not, and a failed write must never look like a stored day.
    const QString root = QDir(dir.path()).filePath(QStringLiteral("occupied"));
    QVERIFY(QDir().mkpath(QDir(root).filePath(QStringLiteral("occasion_days.json"))));
    QVERIFY(!kOccasionDescriptor.occasions.cacheWrite(root, kHalifaxKey, kDayId,
                                                      portTemplateItems()));
    QJsonArray items;
    QVERIFY(!kOccasionDescriptor.occasions.cacheRead(root, kHalifaxKey, kDayId, &items));
}

void TstOccasionDescriptor::repositoryWithNoDiaryChannelServesTheFixture()
{
    FakeArtworkTransport fake;
    AssetChannel identity(fake, kDayIdentityDescriptor);
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity); // no diary wired

    // The fixture is a miss path, so it never checks and never fails: four
    // authored Halifax rows (TP-12 stripped invented diary events), idle, and
    // tagged as the fixture.
    QCOMPARE(repo.occasions().size(), 4);
    QCOMPARE(repo.occasionState(), QStringLiteral("idle"));
    QCOMPARE(repo.occasionSource(), QStringLiteral("fixture"));
    QCOMPARE(fake.calls().size(), 0);

    // No trip at all is the honest empty day, not a fixture tag.
    FixtureRepository nothing(nullptr);
    QVERIFY(nothing.occasions().isEmpty());
    QCOMPARE(nothing.occasionState(), QStringLiteral("idle"));
    QCOMPARE(nothing.occasionSource(), QStringLiteral("none"));
}

void TstOccasionDescriptor::repositoryServesTheFixtureWhileTheChannelIsIdle()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(diaryRoot(dir), portTemplateItems());

    FakeArtworkTransport fake;
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    identity.setCacheRoot(daysRoot(dir));
    occasions.setCacheRoot(diaryRoot(dir)); // no url, no password: K13 idle
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    // K21: look-lock keeps the four authored Halifax fixture rows (TP-12).
    QCOMPARE(repo.occasions().size(), 4);
    QCOMPARE(repo.occasionState(), QStringLiteral("idle"));
    QCOMPARE(repo.occasionSource(), QStringLiteral("fixture"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstOccasionDescriptor::repositoryServesLiveRowsAndTagsTheSourceLive()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(kHalifax);
    configure(occasions, diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    QTRY_COMPARE(repo.occasionState(), QStringLiteral("ready"));
    const QVector<Occasion> rows = repo.occasions();
    QCOMPARE(rows.size(), 6); // the seed graph, not the five fixture rows
    QCOMPARE(rows.at(0).name, QStringLiteral("Ashore / tender"));
    QCOMPARE(rows.at(0).start, QStringLiteral("08:00"));
    QCOMPARE(repo.occasionSource(), QStringLiteral("live"));
    // K8: the day id came from the repository's own visible day, and the
    // visible day is listed once. The second date on the wire is the K23
    // prefetch walk, and it names day-04, never day-03.
    QCOMPARE(listsForDay(fake, kDayId), 1);
    QCOMPARE(listsForDay(fake, QStringLiteral("day-04")), 1);
}

void TstOccasionDescriptor::repositoryPaintsTheHonestEmptyDayNotStaleFixtureRows()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(QJsonArray()));

    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(kHalifax);
    configure(occasions, diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    QTRY_COMPARE(repo.occasionState(), QStringLiteral("empty"));
    // K4 case 2 through the repository: an answered empty day does not fall
    // back to the fixture's five Halifax rows.
    QVERIFY(repo.occasions().isEmpty());
    QCOMPARE(repo.occasionSource(), QStringLiteral("empty"));
}

void TstOccasionDescriptor::repositoryKeepsLastGoodRowsWhenTheListFails()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    writeLastGood(diaryRoot(dir), portTemplateItems());

    FakeArtworkTransport fake;
    scriptCalendar(fake);
    scriptStatus(fake, QStringLiteral("GET"), kOccasionsPath, 500);

    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(kHalifax);
    configure(occasions, diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    QTRY_COMPARE(repo.occasionState(), QStringLiteral("failed"));
    QCOMPARE(repo.occasions().size(), 6); // last-good, not the fixture five
    QCOMPARE(repo.occasionSource(), QStringLiteral("lastGood"));
}

void TstOccasionDescriptor::repositoryEmitsChangedWhenTheListLands()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(kHalifax);
    configure(occasions, diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    QSignalSpy spy(&repo.notifier(), &TripRepositorySignals::changed);
    QVERIFY(spy.isValid());
    QCOMPARE(repo.occasions().size(), 4); // the fixture, until the list lands
    QTRY_COMPARE(repo.occasionState(), QStringLiteral("ready"));
    QVERIFY(spy.count() > 0); // K24: the ViewModel repaints on this signal
    QCOMPARE(repo.occasions().size(), 6);
}

void TstOccasionDescriptor::thisTestBinaryLinksNoNetworkModule()
{
    QFile lists(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(QStringLiteral("host/tests/CMakeLists.txt")));
    QVERIFY(lists.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString text = QString::fromUtf8(lists.readAll());
    lists.close();

    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        if (!line.contains(QStringLiteral("tst_occasion_descriptor")))
            continue;
        QVERIFY2(!line.contains(QStringLiteral("Qt6::Network")), qPrintable(line));
        QVERIFY2(!line.contains(QStringLiteral("TripPlannerNetwork")), qPrintable(line));
    }
    QVERIFY(text.contains(QStringLiteral("tp_add_cpp_test(tst_occasion_descriptor")));
}

/// TDD step 3.5. This store used to open its file with QIODevice::Truncate, so
/// a process killed mid-write left a truncated file and every remembered day
/// went with it - the defect Brief 13 finding F2 took out of the day-identity
/// store while this one kept it. The write is the shared store's now, and a
/// commit that cannot land leaves the previous day exactly where it was.
void TstOccasionDescriptor::aBlockedCommitLeavesThePreviousDayIntact()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString root = dir.path();
    QVERIFY(kOccasionDescriptor.occasions.cacheWrite(root, kHalifaxKey, kDayId,
                                                     portTemplateItems()));

    // A directory standing on the scratch name: the commit cannot start.
    QVERIFY(QDir().mkpath(kvp::AtomicScratchPath(cacheFile(root))));
    QJsonArray fewer = portTemplateItems();
    fewer.removeLast();
    QVERIFY(!kOccasionDescriptor.occasions.cacheWrite(root, kHalifaxKey, kDayId, fewer));

    QJsonArray back;
    QVERIFY(kOccasionDescriptor.occasions.cacheRead(root, kHalifaxKey, kDayId, &back));
    QCOMPARE(back.size(), portTemplateItems().size());
}

QTEST_MAIN(TstOccasionDescriptor)
#include "tst_occasion_descriptor.moc"
