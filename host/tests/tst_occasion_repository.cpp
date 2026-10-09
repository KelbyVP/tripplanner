// Brief 11 seam 2b: the repository owns the diary's prefetch walk and its
// re-list timer. Fake transport only. No Network module on this binary (K20).
//
// What this seam has to prove:
//   K23  the repository walks its OWN days() list after the visible day
//        resolves, asks for one list per other date, caps the walk, and never
//        touches the painted rows while it does it.
//   K24  the 60 s re-list lives here, not in the ViewModel. The timer fires no
//        sooner than the descriptor's interval, never stacks a second request
//        on one already in flight, and the rows follow through changed().
//   K13  a day flip paints from what the prefetch already stored, on the flip
//        stack, without waiting for - or issuing - another GET.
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

#include "ArtworkPipelineLog.h"
#include "AssetChannel.h"
#include "DayIdentityDescriptor.h"
#include "DayTripRepository.h"
#include "FixtureRepository.h"
#include "FixtureTrip.h"
#include "OccasionDescriptor.h"
#include "TripData.h"
#include "fake/FakeArtworkTransport.h"

class TstOccasionRepository : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void theRefreshIntervalIsTheDescriptorSixtySeconds();
    void theRepositoryHandsTheDaysAllAboardToTheDiary();
    void aDayWithNoAllAboardColumnStillPaintsOneRedRow();
    void anAllAboardStoredWithWhitespaceAnswersTheSameToBothReaders();
    void theTimerDoesNotReListBeforeTheInterval();
    void theTimerReListsAfterTheIntervalAndTheRowsFollow();
    void aRefreshWhileOneIsInFlightDoesNotStackASecondList();
    void aNonPositiveRefreshIntervalIsRefused();

    void theRepositoryPrefetchesTheOtherDatedDaysOnce();
    void aPrefetchLeavesTheVisibleRowsAndTheSourceAlone();
    void aPrefetchWithoutADateOrADayIdMakesNoRequest();
    void anIdlePrefetchMakesNoRequest();
    void aPrefetchOnADescriptorWithoutADiaryIsANoop();
    void thePrefetchWalkStopsAtSeventeenOtherDays();
    void aFailedPrefetchStoresNothingAndLeavesTheDiaryAlone();
    void aPrefetchOfAStoredDayAsksNothingAndASecondPrefetchStaysQuiet();
    void aPrefetchAuthFailureDropsTheDateSoTheNextOneCanAsk();
    void aFreshListedDayWithAMissingStoreGoesBackToTheServer();
    void aRepositoryWithoutADiaryChannelPrefetchesNothing();

    void aDayFlipToAPrefetchedDatePaintsItsRowsWithNoNewGet();

    void theOccasionListLogLineNamesStateDateCountAndSource();

    void thisTestBinaryLinksNoNetworkModule();

private:
    FixtureTrip *m_trip{nullptr};
};

namespace {

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kOccasionsPath = QStringLiteral("/api/collections/occasions/records");
const QString kTripsPath = QStringLiteral("/api/collections/trips/records");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");
const QString kHost = QStringLiteral("http://occasion-repository.test");

const QDate kHalifax(2026, 9, 28);
const QDate kSeaDate(2026, 10, 5);
const QString kHalifaxKey = QStringLiteral("2026-09-28");
const QString kSeaKey = QStringLiteral("2026-10-05");
const QString kDayId = QStringLiteral("day-03");
const QString kSeaDayId = QStringLiteral("day-10");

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

QJsonObject occasionJson(const QString &id, const QString &dayId, const QString &start,
                         const QString &label, const QString &kind,
                         const QString &dressCode, const QString &end = QString())
{
    QJsonObject row;
    row.insert(QStringLiteral("id"), id);
    row.insert(QStringLiteral("day"), dayId);
    row.insert(QStringLiteral("label"), label);
    row.insert(QStringLiteral("kind"), kind);
    row.insert(QStringLiteral("start"), start);
    row.insert(QStringLiteral("end"), end);
    row.insert(QStringLiteral("dress_code"), dressCode);
    row.insert(QStringLiteral("eyebrow"), QString());
    row.insert(QStringLiteral("detail"), QString());
    return row;
}

/// The Brief 05 port template: six rows for a port day.
QJsonArray portTemplateItems()
{
    QJsonArray items;
    // Both transit rows carry the Brief 05 windows, so only their ends tell
    // them apart - which is exactly what K10's rule reads.
    items.append(occasionJson(QStringLiteral("o-ashore"), kDayId, QStringLiteral("08:00"),
                              QStringLiteral("Ashore / tender"), QStringLiteral("transit"),
                              QStringLiteral("casual"), QStringLiteral("09:00")));
    items.append(occasionJson(QStringLiteral("o-excursion"), kDayId,
                              QStringLiteral("09:00"),
                              QStringLiteral("Port time / excursion"),
                              QStringLiteral("excursion"), QStringLiteral("casual")));
    items.append(occasionJson(QStringLiteral("o-lunch"), kDayId, QStringLiteral("12:00"),
                              QStringLiteral("Lunch ashore"), QStringLiteral("meal"),
                              QStringLiteral("casual")));
    items.append(occasionJson(QStringLiteral("o-return"), kDayId, QStringLiteral("15:00"),
                              QStringLiteral("Return to ship"), QStringLiteral("transit"),
                              QStringLiteral("casual"), QStringLiteral("16:30")));
    items.append(occasionJson(QStringLiteral("o-dinner"), kDayId, QStringLiteral("18:30"),
                              QStringLiteral("Dinner onboard"), QStringLiteral("dinner"),
                              QStringLiteral("smart casual")));
    items.append(occasionJson(QStringLiteral("o-show"), kDayId, QStringLiteral("20:30"),
                              QStringLiteral("Evening entertainment"),
                              QStringLiteral("show"), QStringLiteral("smart casual")));
    return items;
}

/// The Brief 05 sea template: three rows, and not one of them is red (K10).
QJsonArray seaTemplateItems()
{
    QJsonArray items;
    items.append(occasionJson(QStringLiteral("s-pool"), kSeaDayId,
                              QStringLiteral("10:00"), QStringLiteral("Pool / open deck"),
                              QStringLiteral("pool"), QStringLiteral("casual")));
    items.append(occasionJson(QStringLiteral("s-dinner"), kSeaDayId,
                              QStringLiteral("18:30"), QStringLiteral("Dinner onboard"),
                              QStringLiteral("dinner"), QStringLiteral("smart casual")));
    items.append(occasionJson(QStringLiteral("s-show"), kSeaDayId,
                              QStringLiteral("20:30"),
                              QStringLiteral("Evening entertainment"),
                              QStringLiteral("show"), QStringLiteral("smart casual")));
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

QJsonObject dayJson(const QString &id, const QString &date, const QString &kind,
                    const QString &port, const QString &country,
                    const QString &allAboard = QString())
{
    QJsonObject day;
    day.insert(QStringLiteral("id"), id);
    day.insert(QStringLiteral("date"), date);
    day.insert(QStringLiteral("kind"), kind);
    day.insert(QStringLiteral("place_name"), port);
    day.insert(QStringLiteral("country"), country);
    // Empty by default, which is the shape production wears until migration
    // 013 lands: the K10 rule then paints no red row rather than the wrong one.
    day.insert(QStringLiteral("all_aboard"), allAboard);
    day.insert(QStringLiteral("scope"), QStringLiteral("scope-escape"));
    return day;
}

QJsonObject tripJson(const QString &end)
{
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip-escape"));
    trip.insert(QStringLiteral("ship"), QStringLiteral("Norwegian Escape"));
    trip.insert(QStringLiteral("reservation"), QStringLiteral("65851725"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    trip.insert(QStringLiteral("end"), end);
    return trip;
}

void scriptAuth(FakeArtworkTransport &fake)
{
    ArtworkReply auth;
    auth.status = 200;
    auth.body = QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}");
    fake.script(QStringLiteral("POST"), kAuthPath, auth);
}

void scriptCalendar(FakeArtworkTransport &fake, const QJsonArray &days,
                    const QString &tripEnd = QStringLiteral("2026-10-12"))
{
    scriptAuth(fake);
    QJsonArray trips;
    trips.append(tripJson(tripEnd));
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, listBody(trips));
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(days));
    TpSegmentScript::scriptNone(fake);
}

/// Halifax plus one Atlantic sea day: the flip target of the K13 pin.
QJsonArray halifaxAndSeaDay()
{
    QJsonArray days;
    days.append(dayJson(kDayId, kHalifaxKey, QStringLiteral("port"),
                        QStringLiteral("Halifax"), QStringLiteral("Canada")));
    days.append(dayJson(kSeaDayId, kSeaKey, QStringLiteral("sea"), QString(), QString()));
    return days;
}

QJsonArray justHalifax()
{
    QJsonArray days;
    days.append(dayJson(kDayId, kHalifaxKey, QStringLiteral("port"),
                        QStringLiteral("Halifax"), QStringLiteral("Canada")));
    return days;
}

void configure(AssetChannel &channel, const QString &cacheRoot)
{
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
    channel.setCacheRoot(cacheRoot);
}

QString daysRoot(const QTemporaryDir &dir)
{
    return QDir(dir.path()).filePath(QStringLiteral("days"));
}

QString diaryRoot(const QTemporaryDir &dir)
{
    return QDir(dir.path()).filePath(QStringLiteral("occasions"));
}

/// One stored day, read straight off the collection file. TDD step 3.5 put the
/// diary's last-good in the shared store, one record per date.
QJsonObject cacheRecord(const QString &root, const QString &dateKey)
{
    QFile file(QDir(root).filePath(QStringLiteral("occasion_days.json")));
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

int storedCount(const QString &root, const QString &dateKey)
{
    const QJsonObject entry = cacheRecord(root, dateKey);
    if (entry.isEmpty())
        return -1; // no record at all, which is not the same as an empty day
    return entry.value(QStringLiteral("items")).toArray().size();
}

QString clientRoot()
{
    return QStringLiteral(TP_CLIENT_ROOT);
}

// Brief 10 starts the repository lazily, on its first read. A case that only
// watched the store or the wire would therefore watch a repository that never
// began, and would pass or fail for the wrong reason - so every case below that
// expects traffic reads the repository first and waits for the visible day to
// answer before it judges the walk.

} // namespace

void TstOccasionRepository::init()
{
    ArtworkPipelineLog::instance().setPath(QString()); // no stray log writes
    if (!m_trip) {
        m_trip = new FixtureTrip(this);
        QVERIFY(m_trip->load(QStringLiteral(TP_FIXTURE_JSON)));
    }
    QVERIFY(m_trip->selectDate(kHalifax));
}

void TstOccasionRepository::theRefreshIntervalIsTheDescriptorSixtySeconds()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    identity.setCacheRoot(daysRoot(dir));
    occasions.setCacheRoot(diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    // K24: 60 s, and it comes from the descriptor rather than from a number
    // typed into the repository.
    QCOMPARE(repo.occasionRefreshMs(), 60000);
    QCOMPARE(repo.occasionRefreshMs(), kOccasionDescriptor.refreshMs);
}

void TstOccasionRepository::theRepositoryHandsTheDaysAllAboardToTheDiary()
{
    // The seam K10 was missing. `days.all_aboard` is a day-level column, so the
    // repository is the only thing that can carry it from the identity row to
    // the diary channel. Without that hop the mapper sees an empty all-aboard
    // on every row and the rule is dead on the live path.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    QJsonArray days;
    days.append(dayJson(kDayId, kHalifaxKey, QStringLiteral("port"),
                        QStringLiteral("Halifax"), QStringLiteral("Canada"),
                        QStringLiteral("16:30")));
    scriptCalendar(fake, days);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(kHalifax);
    configure(occasions, diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    QTRY_COMPARE(repo.occasions().size(), 6);
    const QVector<Occasion> rows = repo.occasions();
    int red = 0;
    for (const Occasion &row : rows) {
        if (row.critical)
            ++red;
    }
    QCOMPARE(red, 1);
    QCOMPARE(rows.at(3).name, QStringLiteral("All aboard"));
    QVERIFY(rows.at(3).critical);
    // Same kind, 08:00-09:00. Two red rows on one day is the defect K10 names.
    QCOMPARE(rows.at(0).name, QStringLiteral("Ashore / tender"));
    QVERIFY(!rows.at(0).critical);
}

void TstOccasionRepository::aDayWithNoAllAboardColumnStillPaintsOneRedRow()
{
    // Migration 013 is not on :8091 yet, so every live day arrives with an
    // empty all_aboard - and the day still has a gangway to cross. The LAST
    // transit row is red; never both, and never the 08:00 ashore leg that
    // shares the `transit` kind.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, justHalifax()); // dayJson defaults all_aboard to empty
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(kHalifax);
    configure(occasions, diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    QTRY_COMPARE(repo.occasions().size(), 6);
    int red = 0;
    for (const Occasion &row : repo.occasions()) {
        if (row.critical)
            ++red;
    }
    QCOMPARE(red, 1);
    QCOMPARE(repo.occasions().at(3).name, QStringLiteral("Return to ship"));
    QVERIFY(repo.occasions().at(3).critical);
    QVERIFY(!repo.occasions().at(0).critical);
}

void TstOccasionRepository::anAllAboardStoredWithWhitespaceAnswersTheSameToBothReaders()
{
    // One stored value, two readers, and until this they disagreed. The server
    // validates all_aboard through a parse that TRIMS and 013 puts no pattern
    // on the column, so " 16:30" was a 200 and " 16:30" is what a pre-fix row
    // still returns. The diary trimmed and painted the gangway-close row red;
    // DayRow::allAboardMin went through the strict no-trim parse and stayed
    // absent, so Brief 13's leave-by chip vanished on the very day the diary
    // was warning about that deadline. Both now read one trimmed string.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QJsonArray days;
    days.append(dayJson(kDayId, kHalifaxKey, QStringLiteral("port"),
                        QStringLiteral("Halifax"), QStringLiteral("Canada"),
                        QStringLiteral(" 16:30 ")));
    FakeArtworkTransport fake;
    scriptCalendar(fake, days);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(kHalifax);
    configure(occasions, diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    QTRY_COMPARE(repo.occasions().size(), 6);
    const DayRow *day = repo.visibleDay();
    QVERIFY(day);
    QVERIFY2(day->allAboardMin.has_value(),
             "the leave-by reader dropped a clock the diary reader accepted");
    QCOMPARE(day->allAboardMin.value(), 16 * 60 + 30);
    QVERIFY(repo.occasions().at(3).critical); // Return to ship, ends 16:30
}

void TstOccasionRepository::theTimerDoesNotReListBeforeTheInterval()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, justHalifax());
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
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);

    // The default interval is a minute away, so a quarter second of event loop
    // must not produce a second list.
    QTest::qWait(250);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 1);
}

void TstOccasionRepository::theTimerReListsAfterTheIntervalAndTheRowsFollow()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, justHalifax());
    // The first list is the full port template; the curator then cancels the
    // excursion, so every later list is one row shorter.
    scriptOnce(fake, QStringLiteral("GET"), kOccasionsPath, 200,
               listBody(portTemplateItems()));
    QJsonArray fewer = portTemplateItems();
    fewer.removeAt(1);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200, listBody(fewer));

    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(kHalifax);
    configure(occasions, diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    QTRY_COMPARE(repo.occasions().size(), 6);
    QSignalSpy spy(&repo.notifier(), &TripRepositorySignals::changed);
    QVERIFY(spy.isValid());

    // K24: the re-list is the repository's own timer, and the ViewModel learns
    // about it through changed() and nothing else.
    repo.setOccasionRefreshMs(10);
    QTRY_COMPARE(repo.occasions().size(), 5);
    QVERIFY(fake.count(QStringLiteral("GET"), kOccasionsPath) >= 2);
    QVERIFY(spy.count() > 0);

    // Stop the 10 ms drum before judging the settled state: at that interval a
    // further tick is always about to put the diary back in `checking`, and a
    // race is not the thing under test. What is: a re-list ends `ready` on
    // `live` rows, never stranded in `checking` (K4).
    repo.setOccasionRefreshMs(60000);
    QTRY_COMPARE(repo.occasionState(), QStringLiteral("ready"));
    QCOMPARE(repo.occasions().size(), 5);
    QCOMPARE(repo.occasionSource(), QStringLiteral("live"));
}

void TstOccasionRepository::aRefreshWhileOneIsInFlightDoesNotStackASecondList()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    // Two transports, so the diary's own traffic is counted on its own wire and
    // the calendar's auth cannot be mistaken for the diary's.
    FakeArtworkTransport calendarWire;
    scriptCalendar(calendarWire, justHalifax());
    FakeArtworkTransport diaryWire;
    diaryWire.setAutoDeliver(false); // the diary's auth stays on the wire
    scriptAuth(diaryWire);
    scriptReply(diaryWire, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(portTemplateItems()));

    AssetChannel identity(calendarWire, kDayIdentityDescriptor);
    AssetChannel occasions(diaryWire, kOccasionDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(kHalifax);
    configure(occasions, diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);
    QTRY_COMPARE(repo.occasionState(), QStringLiteral("checking"));

    // The diary's auth is still on the wire. A timer that fired every 10 ms
    // here would queue a list per tick and never let the first one land.
    repo.setOccasionRefreshMs(10);
    QTest::qWait(120);
    QCOMPARE(diaryWire.count(QStringLiteral("POST"), kAuthPath), 1);
    QCOMPARE(diaryWire.count(QStringLiteral("GET"), kOccasionsPath), 0);
    QCOMPARE(repo.occasionState(), QStringLiteral("checking"));
}

void TstOccasionRepository::aNonPositiveRefreshIntervalIsRefused()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    identity.setCacheRoot(daysRoot(dir));
    occasions.setCacheRoot(diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    // A zero or negative interval is a busy loop, not a faster refresh.
    repo.setOccasionRefreshMs(0);
    QCOMPARE(repo.occasionRefreshMs(), 60000);
    repo.setOccasionRefreshMs(-1);
    QCOMPARE(repo.occasionRefreshMs(), 60000);
}

void TstOccasionRepository::theRepositoryPrefetchesTheOtherDatedDaysOnce()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport calendarWire;
    scriptCalendar(calendarWire, halifaxAndSeaDay());
    FakeArtworkTransport diaryWire;
    scriptAuth(diaryWire);
    scriptOnce(diaryWire, QStringLiteral("GET"), kOccasionsPath, 200,
               listBody(portTemplateItems()));
    scriptReply(diaryWire, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(seaTemplateItems()));

    AssetChannel identity(calendarWire, kDayIdentityDescriptor);
    AssetChannel occasions(diaryWire, kOccasionDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(kHalifax);
    configure(occasions, diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    QTRY_COMPARE(repo.occasionState(), QStringLiteral("ready"));
    // K23: the walk is the repository's, it runs after the visible day
    // resolved, and it stores the other date without painting it.
    QTRY_COMPARE(storedCount(diaryRoot(dir), kSeaKey), 3);
    QCOMPARE(storedCount(diaryRoot(dir), kHalifaxKey), 6);
    QCOMPARE(diaryWire.count(QStringLiteral("GET"), kOccasionsPath), 2);

    // One auth for the whole walk, and one request per date: a repaint after
    // each prefetch reply must not restart the walk.
    QCOMPARE(diaryWire.count(QStringLiteral("POST"), kAuthPath), 1);
    QTest::qWait(50);
    QCOMPARE(diaryWire.count(QStringLiteral("GET"), kOccasionsPath), 2);
}

void TstOccasionRepository::aPrefetchLeavesTheVisibleRowsAndTheSourceAlone()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, halifaxAndSeaDay());
    scriptOnce(fake, QStringLiteral("GET"), kOccasionsPath, 200,
               listBody(portTemplateItems()));
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(seaTemplateItems()));

    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(kHalifax);
    configure(occasions, diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    QTRY_COMPARE(repo.occasionState(), QStringLiteral("ready")); // start the day
    QTRY_COMPARE(storedCount(diaryRoot(dir), kSeaKey), 3);
    // The sea day's three rows landed in the store, and Halifax still shows its
    // own six. A prefetch that repainted the visible day would be a wrong-day
    // defect (K5).
    const QVector<Occasion> rows = repo.occasions();
    QCOMPARE(rows.size(), 6);
    QCOMPARE(rows.at(0).name, QStringLiteral("Ashore / tender"));
    QCOMPARE(repo.occasionSource(), QStringLiteral("live"));
    QCOMPARE(repo.occasionState(), QStringLiteral("ready"));
}

void TstOccasionRepository::aPrefetchWithoutADateOrADayIdMakesNoRequest()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(seaTemplateItems()));

    AssetChannel occasions(fake, kOccasionDescriptor);
    configure(occasions, diaryRoot(dir));
    occasions.setOccasionDay(kHalifax, kDayId, QStringLiteral("16:30"));

    // K8 on the prefetch leg too: no day id means no request, and there is no
    // by-date lookup to fall back to.
    occasions.prefetchOccasions(kSeaDate, QString());
    occasions.prefetchOccasions(QDate(), kSeaDayId);
    // The visible day is not a prefetch target; ensureOccasions owns it.
    occasions.prefetchOccasions(kHalifax, kDayId);
    QCOMPARE(fake.calls().size(), 0);
}

void TstOccasionRepository::anIdlePrefetchMakesNoRequest()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(seaTemplateItems()));

    AssetChannel noUrl(fake, kOccasionDescriptor);
    noUrl.setCacheRoot(diaryRoot(dir));
    noUrl.setPassword(QStringLiteral("secret"));
    noUrl.prefetchOccasions(kSeaDate, kSeaDayId);

    AssetChannel noPassword(fake, kOccasionDescriptor);
    noPassword.setCacheRoot(diaryRoot(dir));
    noPassword.setBaseUrl(kHost);
    noPassword.prefetchOccasions(kSeaDate, kSeaDayId);

    // K13: an idle process reaches no host and writes no store, on the prefetch
    // path exactly as on the visible one.
    QCOMPARE(fake.calls().size(), 0);
    QCOMPARE(storedCount(diaryRoot(dir), kSeaKey), -1);
}

void TstOccasionRepository::aPrefetchOnADescriptorWithoutADiaryIsANoop()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    AssetChannel channel(fake, kArtworkDescriptor);
    configure(channel, diaryRoot(dir));
    channel.prefetchOccasions(kSeaDate, kSeaDayId);
    channel.refreshOccasions();

    // K2: three descriptors carry a null diary slot, so both diary entry points
    // are inert on them rather than crashing through a null function pointer.
    QCOMPARE(fake.calls().size(), 0);
}

void TstOccasionRepository::thePrefetchWalkStopsAtSeventeenOtherDays()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // Twenty days on the server: one visible, nineteen candidates, and the walk
    // must stop at seventeen (K23).
    QJsonArray days;
    for (int i = 0; i < 20; ++i) {
        const QDate date = QDate(2026, 9, 26).addDays(i);
        days.append(dayJson(QStringLiteral("day-%1").arg(i, 2, 10, QLatin1Char('0')),
                            date.toString(QStringLiteral("yyyy-MM-dd")),
                            QStringLiteral("sea"), QString(), QString()));
    }

    FakeArtworkTransport fake;
    scriptCalendar(fake, days, QStringLiteral("2026-10-15"));
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(seaTemplateItems()));

    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(QDate(2026, 9, 26));
    configure(occasions, diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    QTRY_COMPARE(repo.occasionState(), QStringLiteral("ready"));
    QTest::qWait(100);
    // One visible list plus a capped seventeen. An Escape sailing is 17 days,
    // and a longer calendar must not turn one paint into a request storm.
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 18);
}

void TstOccasionRepository::aFailedPrefetchStoresNothingAndLeavesTheDiaryAlone()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, halifaxAndSeaDay());
    scriptOnce(fake, QStringLiteral("GET"), kOccasionsPath, 200,
               listBody(portTemplateItems()));
    scriptStatus(fake, QStringLiteral("GET"), kOccasionsPath, 500);

    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(kHalifax);
    configure(occasions, diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    QTRY_COMPARE(repo.occasionState(), QStringLiteral("ready")); // start the day
    QTRY_COMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 2);
    QTest::qWait(50);

    // K23: a failed date is skipped. The visible day keeps its rows, its state
    // and its source, because the failure was never its request.
    QCOMPARE(storedCount(diaryRoot(dir), kSeaKey), -1);
    QCOMPARE(repo.occasions().size(), 6);
    QCOMPARE(repo.occasionState(), QStringLiteral("ready"));
    QCOMPARE(repo.occasionSource(), QStringLiteral("live"));
}

void TstOccasionRepository::aPrefetchOfAStoredDayAsksNothingAndASecondPrefetchStaysQuiet()
{
    // A day already in the store is not a day to list again, and the hit marks
    // the date fresh so the next prefetch of it asks nothing either.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(kOccasionDescriptor.occasions.cacheWrite(diaryRoot(dir), kSeaKey, kSeaDayId,
                                                     seaTemplateItems()));
    FakeArtworkTransport fake;
    scriptAuth(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(seaTemplateItems()));

    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, diaryRoot(dir));
    channel.setOccasionDay(kHalifax, kDayId, QStringLiteral("16:30"));
    channel.prefetchOccasions(kSeaDate, kSeaDayId);
    QCOMPARE(fake.calls().size(), 0);
    QCOMPARE(storedCount(diaryRoot(dir), kSeaKey), 3);

    channel.prefetchOccasions(kSeaDate, kSeaDayId);
    QCOMPARE(fake.calls().size(), 0);
    QCOMPARE(channel.occasionRows().size(), 0);
    QCOMPARE(channel.occasionState(), QStringLiteral("idle"));
}

void TstOccasionRepository::aPrefetchAuthFailureDropsTheDateSoTheNextOneCanAsk()
{
    // One request per date while a prefetch is in flight, and a login that
    // fails drops that hold. The next prefetch is allowed to ask again.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptStatus(fake, QStringLiteral("POST"), kAuthPath, 401);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(seaTemplateItems()));

    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, diaryRoot(dir));
    channel.setOccasionDay(kHalifax, kDayId, QStringLiteral("16:30"));
    channel.prefetchOccasions(kSeaDate, kSeaDayId);
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    channel.prefetchOccasions(kSeaDate, kSeaDayId);
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);

    fake.deliverAll();
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);
    QCOMPARE(storedCount(diaryRoot(dir), kSeaKey), -1);
    QCOMPARE(channel.occasionRows().size(), 0);

    scriptAuth(fake);
    channel.prefetchOccasions(kSeaDate, kSeaDayId);
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 2);
    fake.deliverAll();
    fake.deliverAll();
    QCOMPARE(storedCount(diaryRoot(dir), kSeaKey), 3);
    QCOMPARE(channel.occasionRows().size(), 0);
    QCOMPARE(channel.occasionSource(), QStringLiteral("none"));
}

void TstOccasionRepository::aFreshListedDayWithAMissingStoreGoesBackToTheServer()
{
    // The freshness mark outlives the file. A date listed moments ago whose
    // store row is gone is a miss, so the visible ensure lists it again
    // instead of painting an empty diary from a hit it does not have.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptAuth(fake);
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(seaTemplateItems()));

    AssetChannel channel(fake, kOccasionDescriptor);
    configure(channel, diaryRoot(dir));
    channel.setOccasionDay(kHalifax, kDayId, QStringLiteral("16:30"));
    channel.prefetchOccasions(kSeaDate, kSeaDayId);
    QTRY_COMPARE(storedCount(diaryRoot(dir), kSeaKey), 3);
    QVERIFY(QFile::remove(QDir(diaryRoot(dir)).filePath(QStringLiteral("occasion_days.json"))));
    QCOMPARE(storedCount(diaryRoot(dir), kSeaKey), -1);

    const int before = fake.count(QStringLiteral("GET"), kOccasionsPath);
    channel.setOccasionDay(kSeaDate, kSeaDayId, QString());
    channel.ensureOccasions();
    QTRY_COMPARE(channel.occasionState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), before + 1);
    QCOMPARE(channel.occasionSource(), QStringLiteral("live"));
    QCOMPARE(channel.occasionRows().size(), 3);
    QCOMPARE(channel.occasionRows().at(0).name, QStringLiteral("Pool / open deck"));
    QCOMPARE(storedCount(diaryRoot(dir), kSeaKey), 3);
}

void TstOccasionRepository::aRepositoryWithoutADiaryChannelPrefetchesNothing()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, halifaxAndSeaDay());

    AssetChannel identity(fake, kDayIdentityDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(kHalifax);
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity); // no diary wired

    QCOMPARE(repo.occasionState(), QStringLiteral("idle")); // start the day
    QTRY_COMPARE(repo.days().size(), 2);
    QTest::qWait(50);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);
    QCOMPARE(repo.occasionRefreshMs(), 60000);
    repo.setOccasionRefreshMs(10); // no channel, so nothing to re-list
    QTest::qWait(60);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 0);
}

void TstOccasionRepository::aDayFlipToAPrefetchedDatePaintsItsRowsWithNoNewGet()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    FakeArtworkTransport fake;
    scriptCalendar(fake, halifaxAndSeaDay());
    scriptOnce(fake, QStringLiteral("GET"), kOccasionsPath, 200,
               listBody(portTemplateItems()));
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(seaTemplateItems()));

    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(kHalifax);
    configure(occasions, diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    QTRY_COMPARE(repo.occasionState(), QStringLiteral("ready")); // start the day
    QTRY_COMPARE(storedCount(diaryRoot(dir), kSeaKey), 3);
    const int before = fake.count(QStringLiteral("GET"), kOccasionsPath);
    QCOMPARE(before, 2);

    // The whole point of K23: the prefetch already listed this sea day, so the
    // flip paints the seed sea rows on the flip stack itself - no wait, and no
    // second GET for a day the process listed seconds ago.
    QVERIFY(repo.selectDate(kSeaDate));
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), before);
    const QVector<Occasion> rows = repo.occasions();
    QCOMPARE(rows.size(), 3);
    QCOMPARE(rows.at(0).name, QStringLiteral("Pool / open deck"));
    QCOMPARE(rows.at(0).time, QStringLiteral("10:00 AM"));
    QCOMPARE(rows.at(0).dayId, kSeaDayId);
    // A sea day has no return-to-ship row, so nothing on it is red (K10).
    for (const Occasion &row : rows)
        QVERIFY(!row.critical);
    QCOMPARE(repo.occasionState(), QStringLiteral("ready"));
    QCOMPARE(repo.occasionSource(), QStringLiteral("live"));

    // And flipping back is free too: Halifax was listed by the visible ensure.
    QVERIFY(repo.selectDate(kHalifax));
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), before);
    QCOMPARE(repo.occasions().size(), 6);
}

void TstOccasionRepository::theOccasionListLogLineNamesStateDateCountAndSource()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString logPath = QDir(dir.path()).filePath(QStringLiteral("pipeline.log"));
    ArtworkPipelineLog::instance().setPath(logPath);

    FakeArtworkTransport fake;
    scriptCalendar(fake, halifaxAndSeaDay());
    scriptOnce(fake, QStringLiteral("GET"), kOccasionsPath, 200,
               listBody(portTemplateItems()));
    scriptReply(fake, QStringLiteral("GET"), kOccasionsPath, 200,
                listBody(seaTemplateItems()));

    AssetChannel identity(fake, kDayIdentityDescriptor);
    AssetChannel occasions(fake, kOccasionDescriptor);
    configure(identity, daysRoot(dir));
    identity.setLiveDateOverride(kHalifax);
    configure(occasions, diaryRoot(dir));
    FixtureRepository fixture(m_trip);
    DayTripRepository repo(&fixture, &identity, &occasions);

    QTRY_COMPARE(repo.occasionState(), QStringLiteral("ready")); // start the day
    QTRY_COMPARE(storedCount(diaryRoot(dir), kSeaKey), 3);
    QVERIFY(repo.selectDate(kSeaDate));

    ArtworkPipelineLog::instance().setPath(QString());
    QFile file(logPath);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QString text = QString::fromLatin1(file.readAll());
    file.close();

    // One line per visible ensure: state, date, count, source.
    QVERIFY2(text.contains(QStringLiteral("occasion-list ready 2026-09-28 6 live")),
             qPrintable(text));
    // The flip painted from the store the prefetch filled, and the line says so.
    QVERIFY2(text.contains(QStringLiteral("occasion-list ready 2026-10-05 3 cache")),
             qPrintable(text));
}

void TstOccasionRepository::thisTestBinaryLinksNoNetworkModule()
{
    QFile lists(QDir(QStringLiteral(TP_REPO_ROOT)).filePath(QStringLiteral("host/tests/CMakeLists.txt")));
    QVERIFY(lists.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString text = QString::fromUtf8(lists.readAll());
    lists.close();

    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        if (!line.contains(QStringLiteral("tst_occasion_repository")))
            continue;
        QVERIFY2(!line.contains(QStringLiteral("Qt6::Network")), qPrintable(line));
        QVERIFY2(!line.contains(QStringLiteral("TripPlannerNetwork")), qPrintable(line));
    }
    QVERIFY(text.contains(QStringLiteral("tp_add_cpp_test(tst_occasion_repository")));
}

QTEST_MAIN(TstOccasionRepository)
#include "tst_occasion_repository.moc"
