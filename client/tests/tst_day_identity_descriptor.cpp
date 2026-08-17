// Seam 3: day-identity descriptor on AssetChannel. Fake transport. No Network.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QCoreApplication>
#include <QEventLoop>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QUrlQuery>

#include "AssetCache.h"
#include "AssetChannel.h"
#include "DayIdentityCache.h"
#include "DayIdentityDescriptor.h"
#include "fake/FakeAssetTransport.h"

namespace {

const QString kAuthPath = QStringLiteral("/api/collections/users/auth-with-password");
const QString kTripsPath = QStringLiteral("/api/collections/trips/records");
const QString kTripByIdPath = QStringLiteral("/api/collections/trips/records/trip1");
const QString kDaysPath = QStringLiteral("/api/collections/days/records");
const QString kHost = QStringLiteral("http://artwork-channel.test");

struct DayDef {
    const char *date;
    const char *kind;
    const char *port;
    const char *country;
};

const DayDef kEscapeDays[] = {
    {"2026-09-26", "embark", "New York", "USA"},
    {"2026-09-27", "sea", "Atlantic", ""},
    {"2026-09-28", "port", "Halifax", "Canada"},
    {"2026-09-29", "port", "Sydney NS", "Canada"},
    {"2026-09-30", "sea", "Atlantic crossing", ""},
    {"2026-10-01", "sea", "Atlantic crossing", ""},
    {"2026-10-02", "sea", "Atlantic crossing", ""},
    {"2026-10-03", "sea", "Atlantic crossing", ""},
    {"2026-10-04", "port", "Ponta Delgada", "Portugal"},
    {"2026-10-05", "sea", "", ""},
    {"2026-10-06", "port", "Madeira", "Portugal"},
    {"2026-10-07", "port", "Gibraltar", "UK territory"},
    {"2026-10-08", "port", "Motril", "Spain"},
    {"2026-10-09", "port", "Melilla", "Spain"},
    {"2026-10-10", "port", "Ibiza", "Spain"},
    {"2026-10-11", "port", "Palma de Mallorca", "Spain"},
    {"2026-10-12", "disembark", "Barcelona", "Spain"},
};

QJsonObject tripObject()
{
    QJsonObject trip;
    trip.insert(QStringLiteral("id"), QStringLiteral("trip1"));
    trip.insert(QStringLiteral("name"), QStringLiteral("Norwegian Escape - New York to Barcelona"));
    trip.insert(QStringLiteral("ship"), QStringLiteral("Norwegian Escape"));
    trip.insert(QStringLiteral("reservation"), QStringLiteral("65851725"));
    trip.insert(QStringLiteral("start"), QStringLiteral("2026-09-26"));
    trip.insert(QStringLiteral("end"), QStringLiteral("2026-10-12"));
    return trip;
}

QJsonArray escapeDayItems(int from = 0, int count = 17)
{
    QJsonArray items;
    const int n = static_cast<int>(sizeof(kEscapeDays) / sizeof(kEscapeDays[0]));
    const int last = qMin(from + count, n);
    for (int i = from; i < last; ++i) {
        const DayDef &def = kEscapeDays[i];
        QJsonObject day;
        day.insert(QStringLiteral("id"), QStringLiteral("d-") + QLatin1String(def.date));
        day.insert(QStringLiteral("date"), QLatin1String(def.date));
        day.insert(QStringLiteral("kind"), QLatin1String(def.kind));
        day.insert(QStringLiteral("port_name"), QLatin1String(def.port));
        day.insert(QStringLiteral("country"), QLatin1String(def.country));
        day.insert(QStringLiteral("scope"), QStringLiteral("esc-scope"));
        day.insert(QStringLiteral("ship_time_offset_min"),
                   QLatin1String(def.date) == QLatin1String("2026-09-28") ? 360 : 0);
        items.append(day);
    }
    return items;
}

QByteArray listBody(const QJsonArray &items, int page = 1, int totalPages = 1)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("items"), items);
    obj.insert(QStringLiteral("page"), page);
    obj.insert(QStringLiteral("perPage"), 50);
    obj.insert(QStringLiteral("totalPages"), totalPages);
    obj.insert(QStringLiteral("totalItems"), items.size());
    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

void scriptReply(FakeAssetTransport &fake, const QString &method, const QString &path,
                 int status, const QByteArray &body)
{
    ArtworkReply reply;
    reply.status = status;
    reply.body = body;
    fake.script(method, path, reply);
}

void scriptAuthOk(FakeAssetTransport &fake)
{
    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 200,
                QByteArrayLiteral("{\"token\":\"tok-1\",\"record\":{\"id\":\"u1\"}}"));
}

void scriptOneTrip(FakeAssetTransport &fake)
{
    QJsonArray items;
    items.append(tripObject());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, listBody(items));
}

void scriptAllDays(FakeAssetTransport &fake)
{
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(escapeDayItems()));
}

void scriptHappyPath(FakeAssetTransport &fake)
{
    scriptAuthOk(fake);
    scriptOneTrip(fake);
    scriptAllDays(fake);
}

AssetDescriptor boundDescriptor(AssetCache *cache)
{
    AssetDescriptor d = dayIdentityDescriptor();
    d.cache.store = cache;
    return d;
}

void configure(AssetChannel &channel)
{
    channel.setBaseUrl(kHost);
    channel.setEmail(QStringLiteral("artwork-client@tripplanner.local"));
    channel.setPassword(QStringLiteral("secret"));
}

void settle(AssetChannel &channel)
{
    for (int i = 0; i < 400 && channel.hasInFlightRequest(); ++i)
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
}

const DayIdentityRow *findDay(const DayIdentitySnapshot &snap, const QDate &date)
{
    for (const DayIdentityRow &row : snap.days) {
        if (row.date == date)
            return &row;
    }
    return nullptr;
}

QUrlQuery daysQueryOf(const FakeAssetTransport &fake, int index = 0)
{
    int n = 0;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method == QStringLiteral("GET") && call.url.path() == kDaysPath) {
            if (n == index)
                return QUrlQuery(call.url);
            ++n;
        }
    }
    return {};
}

} // namespace

class TstDayIdentityDescriptor : public QObject
{
    Q_OBJECT

private slots:
    void descriptorIsReadOnlyDayIdentity();
    void authTripAndSeventeenDaysReadyHalifax();
    void readReturnsBeforeFakeDelivers();
    void offsetReachesCacheAndProjectedRow();
    void tripIdHitsRecordThenListsDays();
    void reservationMatchAmongTwoTrips();
    void emptyUrlStaysIdleZeroHttpNoCacheRead();
    void emptyPasswordStaysIdleZeroHttp();
    void statusZeroAfterLastGoodIsOffline();
    void twoPagesConcatenateInDateOrder();
    void readWhileReadySendsZeroExtraHttp();
    void secondRefreshWhileInFlightDrops();
    void auth401IsFailedKeepsLastGood();
    void tripId404IsFailedNoDaysGet();
    void tripId403IsFailedNoDaysGet();
    void tripIdEmptyRecordIsFailedNoDaysGet();
    void zeroTripsIsFailed();
    void manyTripsNoReservationIsFailed();
    void emptyDays200IsFailedDoesNotOverwrite();
    void idleIgnoresFileOnDisk();
    void daysNon200IsFailed();
    void daysStatusZeroIsOffline();
    void tripListNon200IsFailed();
    void invalidDayDatesAreEmptyDays();
    void refreshNonIdentityJustEnsures();
    void identityGettersEmptyBeforeEnsure();
    void pickTripSingleItemWithoutReservation();
    void missingLiveDateOverrideUsesFirstDay();
    void liveDateNotInListUsesFirstRowForLog();
    void ensureWithoutCacheRefStillReady();
};

void TstDayIdentityDescriptor::descriptorIsReadOnlyDayIdentity()
{
    const AssetDescriptor d = dayIdentityDescriptor();
    QCOMPARE(QString(d.name), QStringLiteral("day-identity"));
    QCOMPARE(QString(d.collection), QStringLiteral("days"));
    QVERIFY(d.readOnly);
    QVERIFY(!d.binaryPayload);
    QCOMPARE(d.refreshMs, 0);
    QVERIFY(d.filter);
    QVERIFY(d.subjectKey);
    QVERIFY(d.project);
    SubjectRef subject;
    subject.id = QStringLiteral("trip1");
    const QUrlQuery query = d.filter(subject);
    QCOMPARE(query.queryItemValue(QStringLiteral("page")), QStringLiteral("1"));
    QCOMPARE(query.queryItemValue(QStringLiteral("sort")), QStringLiteral("+date"));
    QCOMPARE(d.subjectKey(subject), QStringLiteral("calendar"));
    subject.key = QStringLiteral("kept");
    QCOMPARE(d.subjectKey(subject), QStringLiteral("kept"));
    QVERIFY(d.project(QJsonArray()).live.isEmpty());

    QJsonArray many;
    QJsonObject a;
    a.insert(QStringLiteral("id"), QStringLiteral("t1"));
    a.insert(QStringLiteral("reservation"), QStringLiteral("111"));
    QJsonObject b;
    b.insert(QStringLiteral("id"), QStringLiteral("t2"));
    b.insert(QStringLiteral("reservation"), QStringLiteral("222"));
    many.append(a);
    many.append(b);
    QVERIFY(pickDayIdentityTrip(many, QString()).isEmpty());
    QVERIFY(pickDayIdentityTrip(many, QStringLiteral("zzz")).isEmpty());
    QCOMPARE(pickDayIdentityTrip(many, QStringLiteral("222")).value(QStringLiteral("id")).toString(),
             QStringLiteral("t2"));

    QJsonObject wrapped;
    QJsonArray items;
    items.append(tripObject());
    wrapped.insert(QStringLiteral("items"), items);
    QVERIFY(dayIdentityTripOk(dayIdentityTripFromReply(wrapped)));
    QVERIFY(!dayIdentityTripOk(dayIdentityTripFromReply(QJsonObject{
        {QStringLiteral("items"), QJsonArray()}})));
    QCOMPARE(dayIdentityTotalPages(QJsonObject()), 1);
    QCOMPARE(dayIdentityTotalPages(QJsonObject{{QStringLiteral("totalPages"), 0}}), 1);
    QCOMPARE(dayIdentityTotalPages(QJsonObject{{QStringLiteral("totalPages"), 3}}), 3);
    QCOMPARE(dayIdentityDaysQuery(QStringLiteral("trip1"), 0).queryItemValue(QStringLiteral("page")),
             QStringLiteral("1"));
}

void TstDayIdentityDescriptor::authTripAndSeventeenDaysReadyHalifax()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.setLiveDateOverride(QDate(2026, 9, 28));
    channel.ensure(boundDescriptor(&cache));
    settle(channel);

    QCOMPARE(channel.identityState(), QStringLiteral("ready"));
    DayIdentitySnapshot snap;
    QVERIFY(DayIdentityCache::fromServerJson(
        QJsonDocument::fromJson(channel.identityText().toUtf8()).object(), &snap));
    QCOMPARE(snap.days.size(), 17);
    const DayIdentityRow *halifax = findDay(snap, QDate(2026, 9, 28));
    QVERIFY(halifax);
    QCOMPARE(halifax->portTitle, QStringLiteral("Halifax, Canada"));
    QCOMPARE(halifax->dayNumber, 3);
    QCOMPARE(halifax->kind, QStringLiteral("port"));
    QCOMPARE(fake.count(QStringLiteral("POST"), kAuthPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kTripsPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 1);
}

void TstDayIdentityDescriptor::readReturnsBeforeFakeDelivers()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.ensure(boundDescriptor(&cache));
    QVERIFY(channel.hasInFlightRequest());
    QCOMPARE(channel.identityState(), QStringLiteral("checking"));
    QVERIFY(channel.identityText().isEmpty()
            || channel.identityState() != QStringLiteral("ready"));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("ready"));
}

void TstDayIdentityDescriptor::offsetReachesCacheAndProjectedRow()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.setCacheRoot(tmp.path());
    channel.setLiveDateOverride(QDate(2026, 9, 28));
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("ready"));

    DayIdentitySnapshot snap;
    QVERIFY(DayIdentityCache::fromServerJson(
        QJsonDocument::fromJson(channel.identityText().toUtf8()).object(), &snap));
    const DayIdentityRow *halifax = findDay(snap, QDate(2026, 9, 28));
    QVERIFY(halifax);
    QCOMPARE(halifax->shipTimeOffsetMin, 360);

    DayIdentityCache disk(tmp.path());
    QVERIFY(disk.write(snap));
    DayIdentitySnapshot again;
    QVERIFY(disk.read(&again));
    const DayIdentityRow *againH = findDay(again, QDate(2026, 9, 28));
    QVERIFY(againH);
    QCOMPARE(againH->shipTimeOffsetMin, 360);
    const QJsonObject obj = QJsonDocument::fromJson(channel.identityText().toUtf8()).object();
    QVERIFY(!obj.contains(QStringLiteral("portTitle")));
    QVERIFY(!obj.contains(QStringLiteral("dayNumber")));
}

void TstDayIdentityDescriptor::tripIdHitsRecordThenListsDays()
{
    FakeAssetTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripByIdPath, 200,
                QJsonDocument(tripObject()).toJson(QJsonDocument::Compact));
    scriptAllDays(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.setTripId(QStringLiteral("trip1"));
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kTripByIdPath), 1);
    QCOMPARE(fake.count(QStringLiteral("GET"), kTripsPath), 0);
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 1);
}

void TstDayIdentityDescriptor::reservationMatchAmongTwoTrips()
{
    FakeAssetTransport fake;
    scriptAuthOk(fake);
    QJsonObject other = tripObject();
    other.insert(QStringLiteral("id"), QStringLiteral("trip2"));
    other.insert(QStringLiteral("reservation"), QStringLiteral("00000000"));
    QJsonArray items;
    items.append(other);
    items.append(tripObject());
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, listBody(items));
    scriptAllDays(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.setReservation(QStringLiteral("65851725"));
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("ready"));
    DayIdentitySnapshot snap;
    QVERIFY(DayIdentityCache::fromServerJson(
        QJsonDocument::fromJson(channel.identityText().toUtf8()).object(), &snap));
    QCOMPARE(snap.trip.id, QStringLiteral("trip1"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 1);
}

void TstDayIdentityDescriptor::emptyUrlStaysIdleZeroHttpNoCacheRead()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    channel.setPassword(QStringLiteral("secret"));
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstDayIdentityDescriptor::emptyPasswordStaysIdleZeroHttp()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    channel.setBaseUrl(kHost);
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("idle"));
    QCOMPARE(fake.calls().size(), 0);
}

void TstDayIdentityDescriptor::statusZeroAfterLastGoodIsOffline()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.setLiveDateOverride(QDate(2026, 9, 28));
    const AssetDescriptor desc = boundDescriptor(&cache);
    channel.ensure(desc);
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("ready"));
    const QString kept = channel.identityText();
    QVERIFY(!kept.isEmpty());

    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.script(QStringLiteral("GET"), kTripsPath, down);
    channel.refresh(desc);
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("offline"));
    QCOMPARE(channel.identityText(), kept);
}

void TstDayIdentityDescriptor::twoPagesConcatenateInDateOrder()
{
    FakeAssetTransport fake;
    scriptAuthOk(fake);
    scriptOneTrip(fake);
    ArtworkReply page1;
    page1.status = 200;
    page1.body = listBody(escapeDayItems(0, 10), 1, 2);
    ArtworkReply page2;
    page2.status = 200;
    page2.body = listBody(escapeDayItems(10, 7), 2, 2);
    fake.scriptOnce(QStringLiteral("GET"), kDaysPath, page1);
    fake.scriptOnce(QStringLiteral("GET"), kDaysPath, page2);

    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.setLiveDateOverride(QDate(2026, 9, 28));
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("ready"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 2);

    const QUrlQuery first = daysQueryOf(fake, 0);
    const QUrlQuery second = daysQueryOf(fake, 1);
    QCOMPARE(first.queryItemValue(QStringLiteral("page")), QStringLiteral("1"));
    QCOMPARE(second.queryItemValue(QStringLiteral("page")), QStringLiteral("2"));
    QCOMPARE(first.queryItemValue(QStringLiteral("perPage")), QStringLiteral("50"));
    QCOMPARE(second.queryItemValue(QStringLiteral("perPage")), QStringLiteral("50"));
    QCOMPARE(first.queryItemValue(QStringLiteral("sort")), QStringLiteral("+date"));
    QCOMPARE(second.queryItemValue(QStringLiteral("sort")), QStringLiteral("+date"));
    QCOMPARE(first.queryItemValue(QStringLiteral("filter")),
             second.queryItemValue(QStringLiteral("filter")));
    QVERIFY(first.queryItemValue(QStringLiteral("filter")).contains(QStringLiteral("trip=")));

    DayIdentitySnapshot snap;
    QVERIFY(DayIdentityCache::fromServerJson(
        QJsonDocument::fromJson(channel.identityText().toUtf8()).object(), &snap));
    QCOMPARE(snap.days.size(), 17);
    QCOMPARE(snap.days.first().date, QDate(2026, 9, 26));
    QCOMPARE(snap.days.last().date, QDate(2026, 10, 12));
}

void TstDayIdentityDescriptor::readWhileReadySendsZeroExtraHttp()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    const AssetDescriptor desc = boundDescriptor(&cache);
    channel.ensure(desc);
    settle(channel);
    const int n = fake.calls().size();
    QVERIFY(n > 0);
    channel.ensure(desc);
    settle(channel);
    QCOMPARE(fake.calls().size(), n);
}

void TstDayIdentityDescriptor::secondRefreshWhileInFlightDrops()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    const AssetDescriptor desc = boundDescriptor(&cache);
    channel.refresh(desc);
    const int n = fake.calls().size();
    QVERIFY(n >= 1);
    channel.refresh(desc);
    QCOMPARE(fake.calls().size(), n);
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("ready"));
}

void TstDayIdentityDescriptor::auth401IsFailedKeepsLastGood()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    const AssetDescriptor desc = boundDescriptor(&cache);
    channel.ensure(desc);
    settle(channel);
    const QString kept = channel.identityText();
    QVERIFY(!kept.isEmpty());

    scriptReply(fake, QStringLiteral("POST"), kAuthPath, 401,
                QByteArrayLiteral("{\"message\":\"no\"}"));
    channel.setPassword(QStringLiteral("bad"));
    channel.refresh(desc);
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityError(), QStringLiteral("login failed"));
    QCOMPARE(channel.identityText(), kept);
}

void TstDayIdentityDescriptor::tripId404IsFailedNoDaysGet()
{
    FakeAssetTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripByIdPath, 404,
                QByteArrayLiteral("{}"));
    scriptAllDays(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.setTripId(QStringLiteral("trip1"));
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityError(), QStringLiteral("trip lookup failed"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstDayIdentityDescriptor::tripId403IsFailedNoDaysGet()
{
    FakeAssetTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripByIdPath, 403,
                QByteArrayLiteral("{}"));
    scriptAllDays(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.setTripId(QStringLiteral("trip1"));
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityError(), QStringLiteral("trip lookup failed"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstDayIdentityDescriptor::tripIdEmptyRecordIsFailedNoDaysGet()
{
    FakeAssetTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripByIdPath, 200,
                QByteArrayLiteral("{}"));
    scriptAllDays(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.setTripId(QStringLiteral("trip1"));
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityError(), QStringLiteral("trip lookup failed"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstDayIdentityDescriptor::zeroTripsIsFailed()
{
    FakeAssetTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, listBody(QJsonArray()));
    scriptAllDays(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityError(), QStringLiteral("no trip"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstDayIdentityDescriptor::manyTripsNoReservationIsFailed()
{
    FakeAssetTransport fake;
    scriptAuthOk(fake);
    QJsonObject other = tripObject();
    other.insert(QStringLiteral("id"), QStringLiteral("trip2"));
    other.insert(QStringLiteral("reservation"), QStringLiteral("00000000"));
    QJsonArray items;
    items.append(tripObject());
    items.append(other);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 200, listBody(items));
    scriptAllDays(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityError(), QStringLiteral("no trip"));
    QCOMPARE(fake.count(QStringLiteral("GET"), kDaysPath), 0);
}

void TstDayIdentityDescriptor::emptyDays200IsFailedDoesNotOverwrite()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    const AssetDescriptor desc = boundDescriptor(&cache);
    channel.ensure(desc);
    settle(channel);
    const QString kept = channel.identityText();
    QVERIFY(!kept.isEmpty());

    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(QJsonArray()));
    channel.refresh(desc);
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityError(), QStringLiteral("empty days"));
    QCOMPARE(channel.identityText(), kept);
}

void TstDayIdentityDescriptor::daysNon200IsFailed()
{
    FakeAssetTransport fake;
    scriptAuthOk(fake);
    scriptOneTrip(fake);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 500,
                QByteArrayLiteral("{}"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityError(), QStringLiteral("day list failed"));
}

void TstDayIdentityDescriptor::daysStatusZeroIsOffline()
{
    FakeAssetTransport fake;
    scriptAuthOk(fake);
    scriptOneTrip(fake);
    ArtworkReply down;
    down.status = 0;
    down.error = QStringLiteral("offline");
    fake.script(QStringLiteral("GET"), kDaysPath, down);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("offline"));
}

void TstDayIdentityDescriptor::tripListNon200IsFailed()
{
    FakeAssetTransport fake;
    scriptAuthOk(fake);
    scriptReply(fake, QStringLiteral("GET"), kTripsPath, 500,
                QByteArrayLiteral("{}"));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityError(), QStringLiteral("no trip"));
}

void TstDayIdentityDescriptor::invalidDayDatesAreEmptyDays()
{
    FakeAssetTransport fake;
    scriptAuthOk(fake);
    scriptOneTrip(fake);
    QJsonArray bad;
    QJsonObject day;
    day.insert(QStringLiteral("id"), QStringLiteral("x"));
    day.insert(QStringLiteral("date"), QStringLiteral("not-a-date"));
    bad.append(day);
    scriptReply(fake, QStringLiteral("GET"), kDaysPath, 200, listBody(bad));
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("failed"));
    QCOMPARE(channel.identityError(), QStringLiteral("empty days"));
}

void TstDayIdentityDescriptor::refreshNonIdentityJustEnsures()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.setPortTitle(QStringLiteral("Halifax, Canada"));
    channel.refresh(artworkDescriptor());
    settle(channel);
}

void TstDayIdentityDescriptor::identityGettersEmptyBeforeEnsure()
{
    FakeAssetTransport fake;
    AssetChannel channel(fake);
    QVERIFY(channel.identityState().isEmpty());
    QVERIFY(channel.identityText().isEmpty());
    QVERIFY(channel.identityError().isEmpty());
}

void TstDayIdentityDescriptor::pickTripSingleItemWithoutReservation()
{
    QJsonArray items;
    items.append(tripObject());
    QCOMPARE(pickDayIdentityTrip(items, QString()).value(QStringLiteral("id")).toString(),
             QStringLiteral("trip1"));
}

void TstDayIdentityDescriptor::missingLiveDateOverrideUsesFirstDay()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("ready"));
    DayIdentitySnapshot snap;
    QVERIFY(DayIdentityCache::fromServerJson(
        QJsonDocument::fromJson(channel.identityText().toUtf8()).object(), &snap));
    QCOMPARE(snap.liveDate, QDate(2026, 9, 26));
    QVERIFY(!DayIdentityCache::fromServerJson(QJsonObject(), nullptr));
}

void TstDayIdentityDescriptor::liveDateNotInListUsesFirstRowForLog()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    configure(channel);
    channel.setLiveDateOverride(QDate(2020, 1, 1));
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("ready"));
}

void TstDayIdentityDescriptor::ensureWithoutCacheRefStillReady()
{
    FakeAssetTransport fake;
    scriptHappyPath(fake);
    AssetChannel channel(fake);
    configure(channel);
    channel.ensure(dayIdentityDescriptor());
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("ready"));
}

void TstDayIdentityDescriptor::idleIgnoresFileOnDisk()
{
    QTemporaryDir tmp;
    QVERIFY(tmp.isValid());
    DayIdentitySnapshot snap;
    snap.trip = {QStringLiteral("trip1"),
                 QStringLiteral("Norwegian Escape"),
                 QStringLiteral("Norwegian Escape"),
                 QStringLiteral("65851725"),
                 QDate(2026, 9, 26),
                 QDate(2026, 10, 12),
                 17};
    snap.liveDate = QDate(2026, 9, 28);
    DayIdentityRow row;
    row.id = QStringLiteral("d-h");
    row.date = QDate(2026, 9, 28);
    row.kind = QStringLiteral("port");
    row.portName = QStringLiteral("Halifax");
    row.country = QStringLiteral("Canada");
    row.shipTimeOffsetMin = 360;
    snap.days.push_back(row);
    DayIdentityCache disk(tmp.path());
    QVERIFY(disk.write(snap));

    FakeAssetTransport fake;
    scriptHappyPath(fake);
    AssetCache cache(tmp.path());
    AssetChannel channel(fake);
    channel.setCacheRoot(tmp.path());
    channel.ensure(boundDescriptor(&cache));
    settle(channel);
    QCOMPARE(channel.identityState(), QStringLiteral("idle"));
    QVERIFY(channel.identityText().isEmpty());
    QCOMPARE(fake.calls().size(), 0);
}

QTEST_MAIN(TstDayIdentityDescriptor)
#include "tst_day_identity_descriptor.moc"
