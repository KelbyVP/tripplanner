#include "TpNoModalDialogs.h"

#include "CatalogRemote.h"
#include "CurrencyConverterService.h"
#include "DayEventStore.h"
#include "ExpenseStore.h"
#include "RecordId.h"
#include "SegmentCatalogStore.h"
#include "TripCatalogStore.h"
#include "fake/FakeArtworkTransport.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

namespace {

ArtworkReply jsonReply(int status, const QJsonObject &obj)
{
    ArtworkReply r;
    r.status = status;
    r.body = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    return r;
}

const QString kTripsPath = QStringLiteral("/api/collections/trips/records");
const QString kSegmentsPath = QStringLiteral("/api/collections/segments/records");
const QString kOccasionsPath = QStringLiteral("/api/collections/occasions/records");
const QString kExpensesPath = QStringLiteral("/api/collections/expenses/records");
const QString kFactsPath = QStringLiteral("/api/collections/facts/records");

QJsonObject catalogPage(int page, int totalPages, const QJsonArray &items)
{
    return QJsonObject{
        {QStringLiteral("page"), page},
        {QStringLiteral("perPage"), 1},
        {QStringLiteral("totalPages"), totalPages},
        {QStringLiteral("totalItems"), items.size()},
        {QStringLiteral("items"), items},
    };
}

QJsonObject tripRow(const QString &id, const QString &name)
{
    return QJsonObject{
        {QStringLiteral("id"), id},
        {QStringLiteral("name"), name},
        {QStringLiteral("type"), QStringLiteral("road")},
        {QStringLiteral("start"), QStringLiteral("2026-07-10 00:00:00.000Z")},
        {QStringLiteral("end"), QStringLiteral("2026-07-14 00:00:00.000Z")},
    };
}

QJsonObject segmentRow(const QString &id, const QString &tripId, const QString &operatorName)
{
    return QJsonObject{
        {QStringLiteral("id"), id},
        {QStringLiteral("trip"), tripId},
        {QStringLiteral("kind"), QStringLiteral("drive")},
        {QStringLiteral("operator"), operatorName},
    };
}

QJsonObject occasionRow(const QString &id, const QString &tripId, const QString &label)
{
    return QJsonObject{
        {QStringLiteral("id"), id},
        {QStringLiteral("kind"), QStringLiteral("other")},
        {QStringLiteral("start"), QStringLiteral("09:30")},
        {QStringLiteral("label"), label},
        {QStringLiteral("expand"), QJsonObject{
            {QStringLiteral("day"), QJsonObject{
                {QStringLiteral("trip"), tripId},
                {QStringLiteral("date"), QStringLiteral("2026-07-11 00:00:00.000Z")},
            }}
        }},
    };
}

QJsonObject expenseRow(const QString &id, const QString &tripId, const QString &note)
{
    return QJsonObject{
        {QStringLiteral("id"), id},
        {QStringLiteral("trip"), tripId},
        {QStringLiteral("amount"), 18.0},
        {QStringLiteral("currency"), QStringLiteral("EUR")},
        {QStringLiteral("note"), note},
        {QStringLiteral("expand"), QJsonObject{
            {QStringLiteral("day"), QJsonObject{
                {QStringLiteral("trip"), tripId},
                {QStringLiteral("date"), QStringLiteral("2026-07-11 00:00:00.000Z")},
            }}
        }},
    };
}

int countListPage(const FakeArtworkTransport &fake, const QString &path, const QString &page)
{
    int n = 0;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method != QLatin1String("GET") || call.url.path() != path)
            continue;
        if (QUrlQuery(call.url).queryItemValue(QStringLiteral("page")) == page)
            ++n;
    }
    return n;
}

struct OpenedCatalogs {
    QTemporaryDir dir;
    TripCatalogStore trips;
    SegmentCatalogStore segments;
    DayEventStore events;
    ExpenseStore expenses;

    bool open()
    {
        if (!dir.isValid())
            return false;
        trips.setStoragePath(dir.filePath(QStringLiteral("trips.sqlite")));
        segments.setStoragePath(dir.filePath(QStringLiteral("segments.sqlite")));
        events.setStoragePath(dir.filePath(QStringLiteral("events.sqlite")));
        expenses.setStoragePath(dir.filePath(QStringLiteral("expenses.sqlite")));
        trips.clear();
        segments.clear();
        events.clear();
        expenses.clear();
        return true;
    }
};

void bindCatalogRemote(CatalogRemote &remote, FakeArtworkTransport &fake, OpenedCatalogs &catalogs)
{
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://tp.test"));
    remote.setBearerFallback([] { return QStringLiteral("jwt-onboard-token"); });
    remote.setScopeFallback([] { return QStringLiteral("scope0000000001"); });
    remote.bindStores(&catalogs.trips, &catalogs.segments, &catalogs.events, &catalogs.expenses);
}

void scriptFacts(FakeArtworkTransport &fake)
{
    fake.script(QStringLiteral("GET"), kFactsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
}

} // namespace

class TstCatalogRemote : public QObject
{
    Q_OBJECT

private slots:
    void localCreatesPushTripsSegmentsAndOccasionsWithJwt();
    void remoteRefreshMergesTripsSegmentsAndOccasionsWithoutEchoPush();
    void expensesPushDeletePullAndLiveCurrencyFactsApply();
    void scopeReloadDoesNotDeleteRemoteEventsOrExpenses();
    void refreshKeepsLocalCatalogEdits();
    void localDeletesReachServerAndAreNotResurrected();
    void refreshPullsLaterCatalogPages();
    void refreshKeepsTombstoneListedOnLaterPage();
    void refreshAbortsWhenLaterTripPageFails();
    void refreshSkipsCollectionWhenLaterPageFails();
    void refreshFailsClosedWhenListExceedsPageCap();
    void deleteNotFoundDropsTombstoneAndIsNotSentAgain();
    void deleteServerErrorKeepsTombstone();
    void undoDuringNotFoundDeleteIsNotDropped();
};

void TstCatalogRemote::localCreatesPushTripsSegmentsAndOccasionsWithJwt()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    TripCatalogStore trips;
    trips.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    trips.clear();

    SegmentCatalogStore segments;
    segments.setStoragePath(dir.filePath(QStringLiteral("segments.json")));
    segments.clear();

    DayEventStore events;
    events.setStoragePath(dir.filePath(QStringLiteral("events.json")));
    events.clear();

    FakeArtworkTransport fake;
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/trips/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("id"), QStringLiteral("ok")}}));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/segments/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("id"), QStringLiteral("ok")}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/days/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/days/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("id"), QStringLiteral("day000000000001")}}));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/occasions/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("id"), QStringLiteral("occ000000000001")}}));
    fake.script(QStringLiteral("DELETE"), QStringLiteral("/api/collections/occasions/records/occ000000000001"),
                jsonReply(204, QJsonObject{}));

    CatalogRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://tp.test"));
    remote.setBearerFallback([] { return QStringLiteral("jwt-onboard-token"); });
    remote.setScopeFallback([] { return QStringLiteral("scope0000000001"); });
    remote.bindStores(&trips, &segments, &events);

    TripCatalogEntry trip;
    trip.id = newPbRecordId();
    QVERIFY(isPbRecordId(trip.id));
    trip.name = QStringLiteral("Pacific Coast");
    trip.kind = QStringLiteral("road");
    trip.start = QDate(2026, 7, 10);
    trip.end = QDate(2026, 7, 14);
    trips.saveTrip(trip);

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/trips/records")), 1);
    QCOMPARE(fake.calls().first().bearer, QStringLiteral("jwt-onboard-token"));

    SegmentCatalogEntry seg;
    seg.id = newPbRecordId();
    seg.tripId = trip.id;
    seg.kind = QStringLiteral("drive");
    seg.operatorName = QStringLiteral("Campervan");
    segments.saveSegment(seg);

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/segments/records")), 1);

    DayEventEntry ev;
    ev.id = QStringLiteral("occ000000000001");
    ev.tripId = trip.id;
    ev.date = QDate(2026, 7, 11);
    ev.start = QStringLiteral("09:30");
    ev.name = QStringLiteral("Big Sur Hike");
    ev.note = QStringLiteral("Trailhead");
    ev.scope = QStringLiteral("Trip");
    events.saveEvent(ev);

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/days/records")), 1);
    QTRY_COMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/occasions/records")), 1);

    events.removeEvent(ev.id);
    QTRY_COMPARE(fake.count(QStringLiteral("DELETE"),
                            QStringLiteral("/api/collections/occasions/records/occ000000000001")), 1);
}

void TstCatalogRemote::remoteRefreshMergesTripsSegmentsAndOccasionsWithoutEchoPush()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    TripCatalogStore trips;
    trips.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    trips.clear();
    SegmentCatalogStore segments;
    segments.setStoragePath(dir.filePath(QStringLiteral("segments.json")));
    segments.clear();
    DayEventStore events;
    events.setStoragePath(dir.filePath(QStringLiteral("events.json")));
    events.clear();

    const QString tripId = QStringLiteral("trp000000000001");
    const QString segId = QStringLiteral("seg000000000001");
    const QString occId = QStringLiteral("occ000000000002");

    FakeArtworkTransport fake;
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trips/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{
                        {QStringLiteral("id"), tripId},
                        {QStringLiteral("name"), QStringLiteral("Kyoto Autumn")},
                        {QStringLiteral("type"), QStringLiteral("general")},
                        {QStringLiteral("start"), QStringLiteral("2026-11-01 00:00:00.000Z")},
                        {QStringLiteral("end"), QStringLiteral("2026-11-05 00:00:00.000Z")},
                    }
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/segments/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{
                        {QStringLiteral("id"), segId},
                        {QStringLiteral("trip"), tripId},
                        {QStringLiteral("kind"), QStringLiteral("stay")},
                        {QStringLiteral("operator"), QStringLiteral("Ryokan")},
                    }
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/occasions/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{
                        {QStringLiteral("id"), occId},
                        {QStringLiteral("kind"), QStringLiteral("other")},
                        {QStringLiteral("start"), QStringLiteral("18:00")},
                        {QStringLiteral("label"), QStringLiteral("Kaiseki Dinner")},
                        {QStringLiteral("note"), QStringLiteral("Gion")},
                        {QStringLiteral("expand"), QJsonObject{
                            {QStringLiteral("day"), QJsonObject{
                                {QStringLiteral("trip"), tripId},
                                {QStringLiteral("date"), QStringLiteral("2026-11-02 00:00:00.000Z")},
                            }}
                        }}
                    }
                }}}));

    CatalogRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://tp.test"));
    remote.setBearerFallback([] { return QStringLiteral("jwt-onboard-token"); });
    remote.setScopeFallback([] { return QStringLiteral("scope0000000001"); });
    remote.bindStores(&trips, &segments, &events);

    bool refreshed = false;
    remote.refresh([&](bool ok, const QString &err) {
        QVERIFY2(ok, qPrintable(err));
        refreshed = true;
    });
    QTRY_VERIFY(refreshed);

    QCOMPARE(trips.find(tripId).name, QStringLiteral("Kyoto Autumn"));
    QCOMPARE(segments.forTrip(tripId).size(), 1);
    QCOMPARE(segments.forTrip(tripId).first().operatorName, QStringLiteral("Ryokan"));
    QCOMPARE(events.forDate(QDate(2026, 11, 2), tripId).size(), 1);
    QCOMPARE(events.forDate(QDate(2026, 11, 2), tripId).first().name, QStringLiteral("Kaiseki Dinner"));
    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/trips/records")), 0);
}

void TstCatalogRemote::expensesPushDeletePullAndLiveCurrencyFactsApply()
{
    CurrencyConverterService::instance()->clearLiveQuotes();

    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    TripCatalogStore trips;
    trips.setStoragePath(dir.filePath(QStringLiteral("trips.sqlite")));
    trips.clear();
    SegmentCatalogStore segments;
    segments.setStoragePath(dir.filePath(QStringLiteral("segments.sqlite")));
    segments.clear();
    DayEventStore events;
    events.setStoragePath(dir.filePath(QStringLiteral("events.sqlite")));
    events.clear();
    ExpenseStore expenses;
    expenses.setStoragePath(dir.filePath(QStringLiteral("expenses.sqlite")));
    expenses.clear();

    const QString tripId = QStringLiteral("trp000000000009");
    const QString localExpId = QStringLiteral("exp000000000001");
    const QString remoteExpId = QStringLiteral("exp000000000002");

    FakeArtworkTransport fake;
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/days/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{{QStringLiteral("id"), QStringLiteral("day000000000009")}}
                }}}));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/expenses/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("id"), localExpId}}));
    fake.script(QStringLiteral("DELETE"),
                QStringLiteral("/api/collections/expenses/records/") + localExpId,
                jsonReply(204, QJsonObject{}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trips/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/segments/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/occasions/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/expenses/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{
                        {QStringLiteral("id"), remoteExpId},
                        {QStringLiteral("trip"), tripId},
                        {QStringLiteral("amount"), 42.50},
                        {QStringLiteral("currency"), QStringLiteral("EUR")},
                        {QStringLiteral("note"), QStringLiteral("Paella")},
                        {QStringLiteral("expand"), QJsonObject{
                            {QStringLiteral("day"), QJsonObject{
                                {QStringLiteral("trip"), tripId},
                                {QStringLiteral("date"), QStringLiteral("2026-10-08 00:00:00.000Z")},
                            }}
                        }}
                    }
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/facts/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{
                        {QStringLiteral("subject_ref"), QStringLiteral("currency/USD")},
                        {QStringLiteral("value"), QJsonObject{
                            {QStringLiteral("quotes"), QJsonObject{
                                {QStringLiteral("EUR"), QJsonObject{{QStringLiteral("per_usd"), 0.95}}}
                            }}
                        }}
                    }
                }}}));

    CatalogRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://tp.test"));
    remote.setBearerFallback([] { return QStringLiteral("jwt-onboard-token"); });
    remote.setScopeFallback([] { return QStringLiteral("scope0000000001"); });
    remote.bindStores(&trips, &segments, &events, &expenses);

    ExpenseEntry localExp;
    localExp.id = localExpId;
    localExp.tripId = tripId;
    localExp.date = QDate(2026, 10, 8);
    localExp.amount = 18.0;
    localExp.currency = QStringLiteral("EUR");
    localExp.note = QStringLiteral("Churros");
    expenses.saveExpense(localExp);

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/expenses/records")), 1);

    expenses.removeExpense(localExpId);
    QTRY_COMPARE(fake.count(QStringLiteral("DELETE"),
                            QStringLiteral("/api/collections/expenses/records/") + localExpId), 1);

    bool refreshed = false;
    remote.refresh([&](bool ok, const QString &err) {
        QVERIFY2(ok, qPrintable(err));
        refreshed = true;
    });
    QTRY_VERIFY(refreshed);

    QCOMPARE(expenses.forTrip(tripId).size(), 1);
    QCOMPARE(expenses.forTrip(tripId).first().note, QStringLiteral("Paella"));
    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/expenses/records")), 1);
    QVERIFY(CurrencyConverterService::instance()->hasLiveQuotes());
    QCOMPARE_LE(std::abs(CurrencyConverterService::instance()->convert(100.0, QStringLiteral("USD"),
                                                                       QStringLiteral("EUR")) - 95.0), 0.01);

    CurrencyConverterService::instance()->clearLiveQuotes();
}

void TstCatalogRemote::scopeReloadDoesNotDeleteRemoteEventsOrExpenses()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    TripCatalogStore trips;
    trips.setStoragePath(dir.filePath(QStringLiteral("trips.json")));
    trips.clear();
    SegmentCatalogStore segments;
    segments.setStoragePath(dir.filePath(QStringLiteral("segments.json")));
    segments.clear();
    DayEventStore events;
    events.setStoragePath(dir.filePath(QStringLiteral("events.json")));
    events.clear();
    ExpenseStore expenses;
    expenses.setStoragePath(dir.filePath(QStringLiteral("expenses.json")));
    expenses.clear();

    const QString tripId = QStringLiteral("trp000000000021");
    const QString occId = QStringLiteral("occ000000000021");
    const QString expId = QStringLiteral("exp000000000021");

    events.setScopeId(QStringLiteral("scope0000000001"));
    expenses.setScopeId(QStringLiteral("scope0000000001"));

    DayEventEntry ev;
    ev.id = occId;
    ev.tripId = tripId;
    ev.date = QDate(2026, 7, 11);
    ev.start = QStringLiteral("09:30");
    ev.name = QStringLiteral("Big Sur Hike");
    ev.scope = QStringLiteral("Trip");
    events.saveEvent(ev);

    ExpenseEntry ex;
    ex.id = expId;
    ex.tripId = tripId;
    ex.date = QDate(2026, 7, 11);
    ex.amount = 18.0;
    ex.currency = QStringLiteral("EUR");
    expenses.saveExpense(ex);

    FakeArtworkTransport fake;
    CatalogRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://tp.test"));
    remote.setBearerFallback([] { return QStringLiteral("jwt-onboard-token"); });
    remote.setScopeFallback([] { return QStringLiteral("scope0000000001"); });
    remote.bindStores(&trips, &segments, &events, &expenses);

    QVERIFY(fake.calls().isEmpty());

    // A scope change reloads the stores. That is not a user delete and must
    // never remove the previous scope's server rows.
    events.setScopeId(QStringLiteral("scope0000000002"));
    expenses.setScopeId(QStringLiteral("scope0000000002"));

    QCOMPARE(fake.count(QStringLiteral("DELETE"),
                        QStringLiteral("/api/collections/occasions/records/") + occId), 0);
    QCOMPARE(fake.count(QStringLiteral("DELETE"),
                        QStringLiteral("/api/collections/expenses/records/") + expId), 0);
    QVERIFY(fake.calls().isEmpty());
}

void drain(FakeArtworkTransport &fake)
{
    for (int i = 0; i < 16; ++i)
        fake.deliverAll();
}

QByteArray bodyOf(const FakeArtworkTransport &fake, const QString &method, const QString &path)
{
    const QVector<ArtworkCall> calls = fake.calls();
    for (int i = calls.size() - 1; i >= 0; --i) {
        if (calls.at(i).method == method && calls.at(i).url.path() == path)
            return calls.at(i).json;
    }
    return {};
}

void TstCatalogRemote::refreshKeepsLocalCatalogEdits()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    TripCatalogStore trips;
    trips.setStoragePath(dir.filePath(QStringLiteral("trips.sqlite")));
    trips.clear();
    SegmentCatalogStore segments;
    segments.setStoragePath(dir.filePath(QStringLiteral("segments.sqlite")));
    segments.clear();
    DayEventStore events;
    events.setStoragePath(dir.filePath(QStringLiteral("events.sqlite")));
    events.clear();
    ExpenseStore expenses;
    expenses.setStoragePath(dir.filePath(QStringLiteral("expenses.sqlite")));
    expenses.clear();

    const QString tripId = QStringLiteral("trp000000000031");
    const QString segId = QStringLiteral("seg000000000031");
    const QString occId = QStringLiteral("occ000000000031");
    const QString expId = QStringLiteral("exp000000000031");
    const QString dayId = QStringLiteral("day000000000031");
    const QString stampBefore = QStringLiteral("2026-07-10 00:00:01.000Z");
    const QString stampAfter = QStringLiteral("2026-07-10 00:00:02.000Z");

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    const QJsonObject dayItem{{QStringLiteral("id"), dayId}};
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/days/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{dayItem}}}));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/trips/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("id"), tripId},
                                           {QStringLiteral("updated"), stampBefore}}));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/segments/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("id"), segId},
                                           {QStringLiteral("updated"), stampBefore}}));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/occasions/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("id"), occId},
                                           {QStringLiteral("updated"), stampBefore}}));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/expenses/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("id"), expId},
                                           {QStringLiteral("updated"), stampBefore}}));
    fake.script(QStringLiteral("PATCH"), QStringLiteral("/api/collections/trips/records/") + tripId,
                jsonReply(200, QJsonObject{{QStringLiteral("id"), tripId},
                                           {QStringLiteral("updated"), stampAfter}}));
    fake.script(QStringLiteral("PATCH"), QStringLiteral("/api/collections/segments/records/") + segId,
                jsonReply(200, QJsonObject{{QStringLiteral("id"), segId},
                                           {QStringLiteral("updated"), stampAfter}}));
    fake.script(QStringLiteral("PATCH"), QStringLiteral("/api/collections/occasions/records/") + occId,
                jsonReply(200, QJsonObject{{QStringLiteral("id"), occId},
                                           {QStringLiteral("updated"), stampAfter}}));
    fake.script(QStringLiteral("PATCH"), QStringLiteral("/api/collections/expenses/records/") + expId,
                jsonReply(200, QJsonObject{{QStringLiteral("id"), expId},
                                           {QStringLiteral("updated"), stampAfter}}));

    const auto staleTrip = QJsonObject{
        {QStringLiteral("id"), tripId},
        {QStringLiteral("name"), QStringLiteral("Pacific Coast")},
        {QStringLiteral("type"), QStringLiteral("road")},
        {QStringLiteral("start"), QStringLiteral("2026-07-10 00:00:00.000Z")},
        {QStringLiteral("end"), QStringLiteral("2026-07-14 00:00:00.000Z")},
        {QStringLiteral("updated"), stampBefore},
    };
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trips/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{staleTrip}}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/segments/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{
                        {QStringLiteral("id"), segId},
                        {QStringLiteral("trip"), tripId},
                        {QStringLiteral("kind"), QStringLiteral("drive")},
                        {QStringLiteral("operator"), QStringLiteral("Campervan")},
                        {QStringLiteral("updated"), stampBefore},
                    }
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/occasions/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{
                        {QStringLiteral("id"), occId},
                        {QStringLiteral("kind"), QStringLiteral("other")},
                        {QStringLiteral("start"), QStringLiteral("09:30")},
                        {QStringLiteral("label"), QStringLiteral("Big Sur Hike")},
                        {QStringLiteral("note"), QStringLiteral("Trailhead")},
                        {QStringLiteral("updated"), stampBefore},
                        {QStringLiteral("expand"), QJsonObject{
                            {QStringLiteral("day"), QJsonObject{
                                {QStringLiteral("trip"), tripId},
                                {QStringLiteral("date"), QStringLiteral("2026-07-11 00:00:00.000Z")},
                            }}
                        }},
                    }
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/expenses/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{
                        {QStringLiteral("id"), expId},
                        {QStringLiteral("trip"), tripId},
                        {QStringLiteral("amount"), 18.0},
                        {QStringLiteral("currency"), QStringLiteral("EUR")},
                        {QStringLiteral("note"), QStringLiteral("Churros")},
                        {QStringLiteral("updated"), stampBefore},
                        {QStringLiteral("expand"), QJsonObject{
                            {QStringLiteral("day"), QJsonObject{
                                {QStringLiteral("trip"), tripId},
                                {QStringLiteral("date"), QStringLiteral("2026-07-11 00:00:00.000Z")},
                            }}
                        }},
                    }
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/facts/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));

    CatalogRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://tp.test"));
    remote.setBearerFallback([] { return QStringLiteral("jwt-onboard-token"); });
    remote.setScopeFallback([] { return QStringLiteral("scope0000000001"); });
    remote.bindStores(&trips, &segments, &events, &expenses);

    TripCatalogEntry trip;
    trip.id = tripId;
    trip.name = QStringLiteral("Pacific Coast");
    trip.kind = QStringLiteral("road");
    trip.start = QDate(2026, 7, 10);
    trip.end = QDate(2026, 7, 14);
    trips.saveTrip(trip);

    SegmentCatalogEntry seg;
    seg.id = segId;
    seg.tripId = tripId;
    seg.kind = QStringLiteral("drive");
    seg.operatorName = QStringLiteral("Campervan");
    segments.saveSegment(seg);

    DayEventEntry ev;
    ev.id = occId;
    ev.tripId = tripId;
    ev.date = QDate(2026, 7, 11);
    ev.start = QStringLiteral("09:30");
    ev.name = QStringLiteral("Big Sur Hike");
    ev.note = QStringLiteral("Trailhead");
    ev.scope = QStringLiteral("Trip");
    events.saveEvent(ev);

    ExpenseEntry ex;
    ex.id = expId;
    ex.tripId = tripId;
    ex.date = QDate(2026, 7, 11);
    ex.amount = 18.0;
    ex.currency = QStringLiteral("EUR");
    ex.note = QStringLiteral("Churros");
    expenses.saveExpense(ex);

    drain(fake);
    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/trips/records")), 1);
    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/segments/records")), 1);
    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/occasions/records")), 1);
    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/expenses/records")), 1);

    trip.name = QStringLiteral("Pacific Coast Edited");
    trips.saveTrip(trip);
    seg.operatorName = QStringLiteral("Campervan Edited");
    segments.saveSegment(seg);
    ev.name = QStringLiteral("Big Sur Hike Edited");
    events.saveEvent(ev);
    ex.note = QStringLiteral("Churros Edited");
    expenses.saveExpense(ex);
    drain(fake);

    const QString tripPatch = QStringLiteral("/api/collections/trips/records/") + tripId;
    const QString segPatch = QStringLiteral("/api/collections/segments/records/") + segId;
    const QString occPatch = QStringLiteral("/api/collections/occasions/records/") + occId;
    const QString expPatch = QStringLiteral("/api/collections/expenses/records/") + expId;
    QCOMPARE(fake.count(QStringLiteral("PATCH"), tripPatch), 1);
    QCOMPARE(fake.count(QStringLiteral("PATCH"), segPatch), 1);
    QCOMPARE(fake.count(QStringLiteral("PATCH"), occPatch), 1);
    QCOMPARE(fake.count(QStringLiteral("PATCH"), expPatch), 1);
    QCOMPARE(QJsonDocument::fromJson(bodyOf(fake, QStringLiteral("PATCH"), tripPatch))
                 .object().value(QStringLiteral("name")).toString(),
             QStringLiteral("Pacific Coast Edited"));

    bool refreshed = false;
    remote.refresh([&](bool ok, const QString &err) {
        QVERIFY2(ok, qPrintable(err));
        refreshed = true;
    });
    drain(fake);
    QVERIFY(refreshed);

    QCOMPARE(trips.find(tripId).name, QStringLiteral("Pacific Coast Edited"));
    QCOMPARE(segments.forTrip(tripId).first().operatorName, QStringLiteral("Campervan Edited"));
    QCOMPARE(events.forDate(QDate(2026, 7, 11), tripId).first().name, QStringLiteral("Big Sur Hike Edited"));
    QCOMPARE(expenses.forTrip(tripId).first().note, QStringLiteral("Churros Edited"));
    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/trips/records")), 1);
    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/segments/records")), 1);
    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/occasions/records")), 1);
    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/expenses/records")), 1);
}

void TstCatalogRemote::localDeletesReachServerAndAreNotResurrected()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    TripCatalogStore trips;
    trips.setStoragePath(dir.filePath(QStringLiteral("trips.sqlite")));
    trips.clear();
    SegmentCatalogStore segments;
    segments.setStoragePath(dir.filePath(QStringLiteral("segments.sqlite")));
    segments.clear();
    DayEventStore events;
    events.setStoragePath(dir.filePath(QStringLiteral("events.sqlite")));
    events.clear();
    ExpenseStore expenses;
    expenses.setStoragePath(dir.filePath(QStringLiteral("expenses.sqlite")));
    expenses.clear();

    const QString tripId = QStringLiteral("trp000000000041");
    const QString segId = QStringLiteral("seg000000000041");
    const QString occId = QStringLiteral("occ000000000041");
    const QString expId = QStringLiteral("exp000000000041");
    const QString dayId = QStringLiteral("day000000000041");

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/days/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{{QStringLiteral("id"), dayId}}
                }}}));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/trips/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("id"), tripId}}));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/segments/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("id"), segId}}));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/occasions/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("id"), occId}}));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/expenses/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("id"), expId}}));
    fake.script(QStringLiteral("DELETE"), QStringLiteral("/api/collections/trips/records/") + tripId,
                jsonReply(204, QJsonObject{}));
    fake.script(QStringLiteral("DELETE"), QStringLiteral("/api/collections/segments/records/") + segId,
                jsonReply(204, QJsonObject{}));
    fake.script(QStringLiteral("DELETE"), QStringLiteral("/api/collections/occasions/records/") + occId,
                jsonReply(204, QJsonObject{}));
    fake.script(QStringLiteral("DELETE"), QStringLiteral("/api/collections/expenses/records/") + expId,
                jsonReply(204, QJsonObject{}));

    const auto listedTrip = QJsonObject{
        {QStringLiteral("id"), tripId},
        {QStringLiteral("name"), QStringLiteral("Pacific Coast")},
        {QStringLiteral("type"), QStringLiteral("road")},
        {QStringLiteral("start"), QStringLiteral("2026-07-10 00:00:00.000Z")},
        {QStringLiteral("end"), QStringLiteral("2026-07-14 00:00:00.000Z")},
        {QStringLiteral("updated"), QStringLiteral("2026-07-10 00:00:03.000Z")},
    };
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trips/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{listedTrip}}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/segments/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{
                        {QStringLiteral("id"), segId},
                        {QStringLiteral("trip"), tripId},
                        {QStringLiteral("kind"), QStringLiteral("drive")},
                        {QStringLiteral("operator"), QStringLiteral("Campervan")},
                    }
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/occasions/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{
                        {QStringLiteral("id"), occId},
                        {QStringLiteral("kind"), QStringLiteral("other")},
                        {QStringLiteral("start"), QStringLiteral("09:30")},
                        {QStringLiteral("label"), QStringLiteral("Big Sur Hike")},
                        {QStringLiteral("expand"), QJsonObject{
                            {QStringLiteral("day"), QJsonObject{
                                {QStringLiteral("trip"), tripId},
                                {QStringLiteral("date"), QStringLiteral("2026-07-11 00:00:00.000Z")},
                            }}
                        }},
                    }
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/expenses/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{
                        {QStringLiteral("id"), expId},
                        {QStringLiteral("trip"), tripId},
                        {QStringLiteral("amount"), 18.0},
                        {QStringLiteral("currency"), QStringLiteral("EUR")},
                        {QStringLiteral("note"), QStringLiteral("Churros")},
                    }
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/facts/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));

    CatalogRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://tp.test"));
    remote.setBearerFallback([] { return QStringLiteral("jwt-onboard-token"); });
    remote.setScopeFallback([] { return QStringLiteral("scope0000000001"); });
    remote.bindStores(&trips, &segments, &events, &expenses);

    TripCatalogEntry trip;
    trip.id = tripId;
    trip.name = QStringLiteral("Pacific Coast");
    trip.kind = QStringLiteral("road");
    trip.start = QDate(2026, 7, 10);
    trip.end = QDate(2026, 7, 14);
    trips.saveTrip(trip);
    SegmentCatalogEntry seg;
    seg.id = segId;
    seg.tripId = tripId;
    seg.kind = QStringLiteral("drive");
    seg.operatorName = QStringLiteral("Campervan");
    segments.saveSegment(seg);
    DayEventEntry ev;
    ev.id = occId;
    ev.tripId = tripId;
    ev.date = QDate(2026, 7, 11);
    ev.start = QStringLiteral("09:30");
    ev.name = QStringLiteral("Big Sur Hike");
    ev.scope = QStringLiteral("Trip");
    events.saveEvent(ev);
    ExpenseEntry ex;
    ex.id = expId;
    ex.tripId = tripId;
    ex.date = QDate(2026, 7, 11);
    ex.amount = 18.0;
    ex.currency = QStringLiteral("EUR");
    ex.note = QStringLiteral("Churros");
    expenses.saveExpense(ex);
    drain(fake);

    trips.removeTrip(tripId);
    segments.removeSegment(segId);
    events.removeEvent(occId);
    expenses.removeExpense(expId);
    drain(fake);

    const QString tripDelete = QStringLiteral("/api/collections/trips/records/") + tripId;
    const QString segDelete = QStringLiteral("/api/collections/segments/records/") + segId;
    const QString occDelete = QStringLiteral("/api/collections/occasions/records/") + occId;
    const QString expDelete = QStringLiteral("/api/collections/expenses/records/") + expId;
    QVERIFY(fake.count(QStringLiteral("DELETE"), tripDelete) >= 1);
    QVERIFY(fake.count(QStringLiteral("DELETE"), segDelete) >= 1);
    QVERIFY(fake.count(QStringLiteral("DELETE"), occDelete) >= 1);
    QVERIFY(fake.count(QStringLiteral("DELETE"), expDelete) >= 1);

    bool refreshed = false;
    remote.refresh([&](bool ok, const QString &err) {
        QVERIFY2(ok, qPrintable(err));
        refreshed = true;
    });
    drain(fake);
    QVERIFY(refreshed);

    QCOMPARE(trips.find(tripId).id, QString());
    QCOMPARE(segments.forTrip(tripId).size(), 0);
    QCOMPARE(events.forDate(QDate(2026, 7, 11), tripId).size(), 0);
    QCOMPARE(expenses.forTrip(tripId).size(), 0);
    QVERIFY(fake.count(QStringLiteral("DELETE"), tripDelete) >= 1);
    QVERIFY(fake.count(QStringLiteral("DELETE"), segDelete) >= 1);
    QVERIFY(fake.count(QStringLiteral("DELETE"), occDelete) >= 1);
    QVERIFY(fake.count(QStringLiteral("DELETE"), expDelete) >= 1);
}

void TstCatalogRemote::refreshPullsLaterCatalogPages()
{
    OpenedCatalogs catalogs;
    QVERIFY(catalogs.open());

    const QString tripId = QStringLiteral("trp0000000000a1");
    FakeArtworkTransport fake;
    fake.scriptOnce(QStringLiteral("GET"), kTripsPath,
                    jsonReply(200, catalogPage(1, 2, QJsonArray{tripRow(tripId, QStringLiteral("Inland"))})));
    fake.scriptOnce(QStringLiteral("GET"), kTripsPath,
                    jsonReply(200, catalogPage(2, 2, QJsonArray{
                        tripRow(QStringLiteral("trp0000000000a2"), QStringLiteral("Coast"))})));
    fake.scriptOnce(QStringLiteral("GET"), kSegmentsPath,
                    jsonReply(200, catalogPage(1, 2, QJsonArray{
                        segmentRow(QStringLiteral("seg0000000000a1"), tripId, QStringLiteral("First Leg"))})));
    fake.scriptOnce(QStringLiteral("GET"), kSegmentsPath,
                    jsonReply(200, catalogPage(2, 2, QJsonArray{
                        segmentRow(QStringLiteral("seg0000000000a2"), tripId, QStringLiteral("Later Leg"))})));
    fake.scriptOnce(QStringLiteral("GET"), kOccasionsPath,
                    jsonReply(200, catalogPage(1, 2, QJsonArray{
                        occasionRow(QStringLiteral("occ0000000000a1"), tripId, QStringLiteral("First Stop"))})));
    fake.scriptOnce(QStringLiteral("GET"), kOccasionsPath,
                    jsonReply(200, catalogPage(2, 2, QJsonArray{
                        occasionRow(QStringLiteral("occ0000000000a2"), tripId, QStringLiteral("Later Stop"))})));
    fake.scriptOnce(QStringLiteral("GET"), kExpensesPath,
                    jsonReply(200, catalogPage(1, 2, QJsonArray{
                        expenseRow(QStringLiteral("exp0000000000a1"), tripId, QStringLiteral("First Bill"))})));
    fake.scriptOnce(QStringLiteral("GET"), kExpensesPath,
                    jsonReply(200, catalogPage(2, 2, QJsonArray{
                        expenseRow(QStringLiteral("exp0000000000a2"), tripId, QStringLiteral("Later Bill"))})));
    scriptFacts(fake);

    CatalogRemote remote;
    bindCatalogRemote(remote, fake, catalogs);

    bool finished = false;
    bool ok = false;
    QString error;
    remote.refresh([&](bool refreshOk, const QString &err) {
        ok = refreshOk;
        error = err;
        finished = true;
    });
    QTRY_VERIFY(finished);
    QVERIFY2(ok, qPrintable(error));

    QCOMPARE(fake.count(QStringLiteral("GET"), kTripsPath), 2);
    QCOMPARE(fake.count(QStringLiteral("GET"), kSegmentsPath), 2);
    QCOMPARE(fake.count(QStringLiteral("GET"), kOccasionsPath), 2);
    QCOMPARE(fake.count(QStringLiteral("GET"), kExpensesPath), 2);
    QCOMPARE(countListPage(fake, kTripsPath, QStringLiteral("2")), 1);
    QCOMPARE(countListPage(fake, kSegmentsPath, QStringLiteral("2")), 1);
    QCOMPARE(countListPage(fake, kOccasionsPath, QStringLiteral("2")), 1);
    QCOMPARE(countListPage(fake, kExpensesPath, QStringLiteral("2")), 1);
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method != QLatin1String("GET"))
            continue;
        if (call.url.path() == kTripsPath || call.url.path() == kSegmentsPath
            || call.url.path() == kOccasionsPath || call.url.path() == kExpensesPath) {
            QCOMPARE(QUrlQuery(call.url).queryItemValue(QStringLiteral("perPage")),
                     QStringLiteral("200"));
        }
        if (call.url.path() == kOccasionsPath || call.url.path() == kExpensesPath) {
            QCOMPARE(QUrlQuery(call.url).queryItemValue(QStringLiteral("expand")),
                     QStringLiteral("day"));
        }
    }

    QCOMPARE(catalogs.trips.find(QStringLiteral("trp0000000000a2")).name, QStringLiteral("Coast"));
    QCOMPARE(catalogs.trips.find(tripId).name, QStringLiteral("Inland"));
    QCOMPARE(catalogs.segments.forTrip(tripId).size(), 2);
    QStringList operators;
    for (const SegmentCatalogEntry &seg : catalogs.segments.forTrip(tripId))
        operators.append(seg.operatorName);
    QVERIFY(operators.contains(QStringLiteral("Later Leg")));
    QCOMPARE(catalogs.events.forDate(QDate(2026, 7, 11), tripId).size(), 2);
    QStringList labels;
    for (const DayEventEntry &ev : catalogs.events.forDate(QDate(2026, 7, 11), tripId))
        labels.append(ev.name);
    QVERIFY(labels.contains(QStringLiteral("Later Stop")));
    QCOMPARE(catalogs.expenses.forTrip(tripId).size(), 2);
    QStringList notes;
    for (const ExpenseEntry &ex : catalogs.expenses.forTrip(tripId))
        notes.append(ex.note);
    QVERIFY(notes.contains(QStringLiteral("Later Bill")));
}

void TstCatalogRemote::refreshKeepsTombstoneListedOnLaterPage()
{
    OpenedCatalogs catalogs;
    QVERIFY(catalogs.open());

    const QString tripId = QStringLiteral("trp0000000000p1");
    const QString tripTomb = QStringLiteral("trp0000000000p2");
    const QString tripGone = QStringLiteral("trp0000000000p3");
    const QString segTomb = QStringLiteral("seg0000000000p2");
    const QString segGone = QStringLiteral("seg0000000000p3");
    const QString occTomb = QStringLiteral("occ0000000000p2");
    const QString occGone = QStringLiteral("occ0000000000p3");
    const QString expTomb = QStringLiteral("exp0000000000p2");
    const QString expGone = QStringLiteral("exp0000000000p3");

    catalogs.trips.syncMarks().noteTombstone(tripTomb);
    catalogs.trips.syncMarks().noteTombstone(tripGone);
    catalogs.segments.syncMarks().noteTombstone(segTomb);
    catalogs.segments.syncMarks().noteTombstone(segGone);
    catalogs.events.syncMarks().noteTombstone(occTomb);
    catalogs.events.syncMarks().noteTombstone(occGone);
    catalogs.expenses.syncMarks().noteTombstone(expTomb);
    catalogs.expenses.syncMarks().noteTombstone(expGone);

    FakeArtworkTransport fake;
    fake.scriptOnce(QStringLiteral("GET"), kTripsPath,
                    jsonReply(200, catalogPage(1, 2, QJsonArray{
                        tripRow(tripId, QStringLiteral("First Page"))})));
    fake.scriptOnce(QStringLiteral("GET"), kTripsPath,
                    jsonReply(200, catalogPage(2, 2, QJsonArray{
                        tripRow(tripTomb, QStringLiteral("Deleted Trip"))})));
    fake.script(QStringLiteral("GET"), kTripsPath,
                jsonReply(200, catalogPage(1, 1, QJsonArray{
                    tripRow(tripTomb, QStringLiteral("Deleted Trip")),
                    tripRow(tripGone, QStringLiteral("Came Back")),
                })));
    fake.scriptOnce(QStringLiteral("GET"), kSegmentsPath,
                    jsonReply(200, catalogPage(1, 2, QJsonArray{
                        segmentRow(QStringLiteral("seg0000000000p1"), tripId, QStringLiteral("First Leg"))})));
    fake.scriptOnce(QStringLiteral("GET"), kSegmentsPath,
                    jsonReply(200, catalogPage(2, 2, QJsonArray{
                        segmentRow(segTomb, tripId, QStringLiteral("Deleted Leg"))})));
    fake.script(QStringLiteral("GET"), kSegmentsPath,
                jsonReply(200, catalogPage(1, 1, QJsonArray{
                    segmentRow(segTomb, tripId, QStringLiteral("Deleted Leg")),
                    segmentRow(segGone, tripId, QStringLiteral("Came Back")),
                })));
    fake.scriptOnce(QStringLiteral("GET"), kOccasionsPath,
                    jsonReply(200, catalogPage(1, 2, QJsonArray{
                        occasionRow(QStringLiteral("occ0000000000p1"), tripId, QStringLiteral("First Stop"))})));
    fake.scriptOnce(QStringLiteral("GET"), kOccasionsPath,
                    jsonReply(200, catalogPage(2, 2, QJsonArray{
                        occasionRow(occTomb, tripId, QStringLiteral("Deleted Stop"))})));
    fake.script(QStringLiteral("GET"), kOccasionsPath,
                jsonReply(200, catalogPage(1, 1, QJsonArray{
                    occasionRow(occTomb, tripId, QStringLiteral("Deleted Stop")),
                    occasionRow(occGone, tripId, QStringLiteral("Came Back")),
                })));
    fake.scriptOnce(QStringLiteral("GET"), kExpensesPath,
                    jsonReply(200, catalogPage(1, 2, QJsonArray{
                        expenseRow(QStringLiteral("exp0000000000p1"), tripId, QStringLiteral("First Bill"))})));
    fake.scriptOnce(QStringLiteral("GET"), kExpensesPath,
                    jsonReply(200, catalogPage(2, 2, QJsonArray{
                        expenseRow(expTomb, tripId, QStringLiteral("Deleted Bill"))})));
    fake.script(QStringLiteral("GET"), kExpensesPath,
                jsonReply(200, catalogPage(1, 1, QJsonArray{
                    expenseRow(expTomb, tripId, QStringLiteral("Deleted Bill")),
                    expenseRow(expGone, tripId, QStringLiteral("Came Back")),
                })));
    scriptFacts(fake);

    CatalogRemote remote;
    bindCatalogRemote(remote, fake, catalogs);

    bool finished = false;
    bool ok = false;
    QString error;
    remote.refresh([&](bool refreshOk, const QString &err) {
        ok = refreshOk;
        error = err;
        finished = true;
    });
    QTRY_VERIFY(finished);
    QVERIFY2(ok, qPrintable(error));
    QCOMPARE(catalogs.trips.find(tripId).name, QStringLiteral("First Page"));

    QVERIFY2(catalogs.trips.syncMarks().tombstoned(tripTomb),
             "tombstone whose server row is on page 2 was dropped");
    QVERIFY2(catalogs.segments.syncMarks().tombstoned(segTomb),
             "segment tombstone whose server row is on page 2 was dropped");
    QVERIFY2(catalogs.events.syncMarks().tombstoned(occTomb),
             "occasion tombstone whose server row is on page 2 was dropped");
    QVERIFY2(catalogs.expenses.syncMarks().tombstoned(expTomb),
             "expense tombstone whose server row is on page 2 was dropped");
    QCOMPARE(catalogs.trips.find(tripTomb).id, QString());
    QCOMPARE(catalogs.segments.forTrip(tripId).size(), 1);
    QCOMPARE(catalogs.events.forDate(QDate(2026, 7, 11), tripId).size(), 1);
    QCOMPARE(catalogs.expenses.forTrip(tripId).size(), 1);
    QVERIFY(!catalogs.trips.syncMarks().tombstoned(tripGone));
    QVERIFY(!catalogs.segments.syncMarks().tombstoned(segGone));
    QVERIFY(!catalogs.events.syncMarks().tombstoned(occGone));
    QVERIFY(!catalogs.expenses.syncMarks().tombstoned(expGone));

    finished = false;
    remote.refresh([&](bool refreshOk, const QString &err) {
        ok = refreshOk;
        error = err;
        finished = true;
    });
    QTRY_VERIFY(finished);
    QVERIFY2(ok, qPrintable(error));

    QVERIFY(catalogs.trips.syncMarks().tombstoned(tripTomb));
    QVERIFY(catalogs.segments.syncMarks().tombstoned(segTomb));
    QVERIFY(catalogs.events.syncMarks().tombstoned(occTomb));
    QVERIFY(catalogs.expenses.syncMarks().tombstoned(expTomb));
    QCOMPARE(catalogs.trips.find(tripTomb).id, QString());
    QCOMPARE(catalogs.trips.find(tripGone).name, QStringLiteral("Came Back"));
    bool segGoneLanded = false;
    bool segTombLanded = false;
    for (const SegmentCatalogEntry &seg : catalogs.segments.forTrip(tripId)) {
        if (seg.id == segGone)
            segGoneLanded = true;
        if (seg.id == segTomb)
            segTombLanded = true;
    }
    QVERIFY(segGoneLanded);
    QVERIFY(!segTombLanded);
    bool occGoneLanded = false;
    bool occTombLanded = false;
    for (const DayEventEntry &ev : catalogs.events.forDate(QDate(2026, 7, 11), tripId)) {
        if (ev.id == occGone)
            occGoneLanded = true;
        if (ev.id == occTomb)
            occTombLanded = true;
    }
    QVERIFY(occGoneLanded);
    QVERIFY(!occTombLanded);
    bool expGoneLanded = false;
    bool expTombLanded = false;
    for (const ExpenseEntry &ex : catalogs.expenses.forTrip(tripId)) {
        if (ex.id == expGone)
            expGoneLanded = true;
        if (ex.id == expTomb)
            expTombLanded = true;
    }
    QVERIFY(expGoneLanded);
    QVERIFY(!expTombLanded);
}

void TstCatalogRemote::refreshAbortsWhenLaterTripPageFails()
{
    OpenedCatalogs catalogs;
    QVERIFY(catalogs.open());

    const QString localId = QStringLiteral("trp0000000000d2");
    const QString tombId = QStringLiteral("trp0000000000d3");
    const QString remoteId = QStringLiteral("trp0000000000d1");
    TripCatalogEntry stay;
    stay.id = localId;
    stay.name = QStringLiteral("Stay");
    stay.kind = QStringLiteral("road");
    stay.start = QDate(2026, 7, 10);
    stay.end = QDate(2026, 7, 14);
    catalogs.trips.saveTrip(stay);
    catalogs.trips.syncMarks().noteTombstone(tombId);

    FakeArtworkTransport fake;
    fake.scriptOnce(QStringLiteral("GET"), kTripsPath,
                    jsonReply(200, catalogPage(1, 2, QJsonArray{
                        tripRow(remoteId, QStringLiteral("From Server"))})));
    ArtworkReply denied;
    denied.status = 500;
    fake.scriptOnce(QStringLiteral("GET"), kTripsPath, denied);
    scriptFacts(fake);

    CatalogRemote remote;
    bindCatalogRemote(remote, fake, catalogs);

    bool finished = false;
    bool ok = true;
    QString error;
    remote.refresh([&](bool refreshOk, const QString &err) {
        ok = refreshOk;
        error = err;
        finished = true;
    });
    QTRY_VERIFY(finished);
    QVERIFY2(!ok, "a failed later trips page still reported success");
    QCOMPARE(error, QStringLiteral("HTTP 500"));
    QCOMPARE(catalogs.trips.find(remoteId).id, QString());
    QCOMPARE(catalogs.trips.find(localId).name, QStringLiteral("Stay"));
    QVERIFY2(catalogs.trips.syncMarks().tombstoned(tombId),
             "trip tombstone was dropped after a failed later page");
    QCOMPARE(fake.count(QStringLiteral("GET"), kSegmentsPath), 0);
}

void TstCatalogRemote::refreshSkipsCollectionWhenLaterPageFails()
{
    OpenedCatalogs catalogs;
    QVERIFY(catalogs.open());

    const QString tripId = QStringLiteral("trp0000000000f9");
    const QString segKeep = QStringLiteral("seg0000000000k1");
    const QString segRemote = QStringLiteral("seg0000000000f1");
    const QString segTomb = QStringLiteral("seg0000000000f2");
    const QString occKeep = QStringLiteral("occ0000000000k1");
    const QString occRemote = QStringLiteral("occ0000000000f1");
    const QString occTomb = QStringLiteral("occ0000000000f2");
    const QString expKeep = QStringLiteral("exp0000000000k1");
    const QString expRemote = QStringLiteral("exp0000000000f1");
    const QString expTomb = QStringLiteral("exp0000000000f2");

    SegmentCatalogEntry keepSeg;
    keepSeg.id = segKeep;
    keepSeg.tripId = tripId;
    keepSeg.kind = QStringLiteral("drive");
    keepSeg.operatorName = QStringLiteral("Keep Leg");
    catalogs.segments.saveSegment(keepSeg);
    catalogs.segments.syncMarks().noteTombstone(segTomb);

    DayEventEntry keepEv;
    keepEv.id = occKeep;
    keepEv.tripId = tripId;
    keepEv.date = QDate(2026, 7, 11);
    keepEv.start = QStringLiteral("09:30");
    keepEv.name = QStringLiteral("Keep Stop");
    keepEv.scope = QStringLiteral("Trip");
    catalogs.events.saveEvent(keepEv);
    catalogs.events.syncMarks().noteTombstone(occTomb);

    ExpenseEntry keepEx;
    keepEx.id = expKeep;
    keepEx.tripId = tripId;
    keepEx.date = QDate(2026, 7, 11);
    keepEx.amount = 12.0;
    keepEx.currency = QStringLiteral("EUR");
    keepEx.note = QStringLiteral("Keep Bill");
    catalogs.expenses.saveExpense(keepEx);
    catalogs.expenses.syncMarks().noteTombstone(expTomb);

    FakeArtworkTransport fake;
    fake.script(QStringLiteral("GET"), kTripsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    tripRow(tripId, QStringLiteral("Fetched"))}}}));
    ArtworkReply denied;
    denied.status = 500;
    denied.error = QStringLiteral("connection reset");
    fake.scriptOnce(QStringLiteral("GET"), kSegmentsPath,
                    jsonReply(200, catalogPage(1, 2, QJsonArray{
                        segmentRow(segRemote, tripId, QStringLiteral("Remote Leg"))})));
    fake.scriptOnce(QStringLiteral("GET"), kSegmentsPath, denied);
    fake.scriptOnce(QStringLiteral("GET"), kOccasionsPath,
                    jsonReply(200, catalogPage(1, 2, QJsonArray{
                        occasionRow(occRemote, tripId, QStringLiteral("Remote Stop"))})));
    fake.scriptOnce(QStringLiteral("GET"), kOccasionsPath, denied);
    fake.scriptOnce(QStringLiteral("GET"), kExpensesPath,
                    jsonReply(200, catalogPage(1, 2, QJsonArray{
                        expenseRow(expRemote, tripId, QStringLiteral("Remote Bill"))})));
    fake.scriptOnce(QStringLiteral("GET"), kExpensesPath, denied);
    scriptFacts(fake);

    CatalogRemote remote;
    bindCatalogRemote(remote, fake, catalogs);

    bool finished = false;
    bool ok = false;
    QString error;
    remote.refresh([&](bool refreshOk, const QString &err) {
        ok = refreshOk;
        error = err;
        finished = true;
    });
    QTRY_VERIFY(finished);
    QVERIFY2(ok, qPrintable(error));
    QCOMPARE(catalogs.trips.find(tripId).name, QStringLiteral("Fetched"));

    QVERIFY2(catalogs.segments.syncMarks().tombstoned(segTomb),
             "segment tombstone was dropped after a failed later page");
    QVERIFY2(catalogs.events.syncMarks().tombstoned(occTomb),
             "occasion tombstone was dropped after a failed later page");
    QVERIFY2(catalogs.expenses.syncMarks().tombstoned(expTomb),
             "expense tombstone was dropped after a failed later page");

    bool sawSegRemote = false;
    bool sawSegKeep = false;
    for (const SegmentCatalogEntry &seg : catalogs.segments.segments()) {
        if (seg.id == segRemote)
            sawSegRemote = true;
        if (seg.id == segKeep && seg.operatorName == QStringLiteral("Keep Leg"))
            sawSegKeep = true;
    }
    QVERIFY2(!sawSegRemote, "page 1 of a failed segment list was applied");
    QVERIFY(sawSegKeep);

    bool sawOccRemote = false;
    bool sawOccKeep = false;
    for (const DayEventEntry &ev : catalogs.events.events()) {
        if (ev.id == occRemote)
            sawOccRemote = true;
        if (ev.id == occKeep && ev.name == QStringLiteral("Keep Stop"))
            sawOccKeep = true;
    }
    QVERIFY2(!sawOccRemote, "page 1 of a failed occasion list was applied");
    QVERIFY(sawOccKeep);

    bool sawExpRemote = false;
    bool sawExpKeep = false;
    for (const ExpenseEntry &ex : catalogs.expenses.expenses()) {
        if (ex.id == expRemote)
            sawExpRemote = true;
        if (ex.id == expKeep && ex.note == QStringLiteral("Keep Bill"))
            sawExpKeep = true;
    }
    QVERIFY2(!sawExpRemote, "page 1 of a failed expense list was applied");
    QVERIFY(sawExpKeep);
}

void TstCatalogRemote::refreshFailsClosedWhenListExceedsPageCap()
{
    OpenedCatalogs catalogs;
    QVERIFY(catalogs.open());

    const QString remoteId = QStringLiteral("trp0000000000e1");
    const QString tombId = QStringLiteral("trp0000000000e2");
    catalogs.trips.syncMarks().noteTombstone(tombId);

    FakeArtworkTransport fake;
    fake.script(QStringLiteral("GET"), kTripsPath,
                jsonReply(200, catalogPage(1, 100000, QJsonArray{
                    tripRow(remoteId, QStringLiteral("Too Many"))})));

    CatalogRemote remote;
    bindCatalogRemote(remote, fake, catalogs);

    bool finished = false;
    bool ok = true;
    QString error;
    remote.refresh([&](bool refreshOk, const QString &err) {
        ok = refreshOk;
        error = err;
        finished = true;
    });
    QTRY_VERIFY_WITH_TIMEOUT(finished, 15000);
    QVERIFY2(!ok, "a list that never ends still reported success");
    QCOMPARE(error, QStringLiteral("catalog page cap"));
    QCOMPARE(catalogs.trips.find(remoteId).id, QString());
    QVERIFY(catalogs.trips.syncMarks().tombstoned(tombId));
    const int tripGets = fake.count(QStringLiteral("GET"), kTripsPath);
    QVERIFY(tripGets > 1);
    QVERIFY(tripGets <= 50);
    QCOMPARE(fake.count(QStringLiteral("GET"), kSegmentsPath), 0);
}

void saveFour(OpenedCatalogs &catalogs, const QString &tripId, const QString &segId,
              const QString &occId, const QString &expId, const QString &name)
{
    TripCatalogEntry trip;
    trip.id = tripId;
    trip.name = name;
    trip.kind = QStringLiteral("road");
    trip.start = QDate(2026, 7, 10);
    trip.end = QDate(2026, 7, 14);
    catalogs.trips.saveTrip(trip);

    SegmentCatalogEntry seg;
    seg.id = segId;
    seg.tripId = tripId;
    seg.kind = QStringLiteral("drive");
    seg.operatorName = name;
    catalogs.segments.saveSegment(seg);

    DayEventEntry ev;
    ev.id = occId;
    ev.tripId = tripId;
    ev.date = QDate(2026, 7, 11);
    ev.start = QStringLiteral("09:30");
    ev.name = name;
    ev.scope = QStringLiteral("Trip");
    catalogs.events.saveEvent(ev);

    ExpenseEntry ex;
    ex.id = expId;
    ex.tripId = tripId;
    ex.date = QDate(2026, 7, 11);
    ex.amount = 18.0;
    ex.currency = QStringLiteral("EUR");
    ex.note = name;
    catalogs.expenses.saveExpense(ex);
}

void scriptCreatesAndDays(FakeArtworkTransport &fake)
{
    const auto okRow = [](const QString &id) {
        return jsonReply(200, QJsonObject{{QStringLiteral("id"), id},
                                          {QStringLiteral("updated"),
                                           QStringLiteral("2026-07-20 00:00:00.000Z")}});
    };
    fake.script(QStringLiteral("POST"), kTripsPath, okRow(QStringLiteral("trp0000000000ok")));
    fake.script(QStringLiteral("POST"), kSegmentsPath, okRow(QStringLiteral("seg0000000000ok")));
    fake.script(QStringLiteral("POST"), kOccasionsPath, okRow(QStringLiteral("occ0000000000ok")));
    fake.script(QStringLiteral("POST"), kExpensesPath, okRow(QStringLiteral("exp0000000000ok")));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/days/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{{QStringLiteral("id"), QStringLiteral("day0000000000ok")}}
                }}}));
}

void TstCatalogRemote::deleteNotFoundDropsTombstoneAndIsNotSentAgain()
{
    OpenedCatalogs catalogs;
    QVERIFY(catalogs.open());
    const QString tripId = QStringLiteral("trp4040000000a1");
    const QString segId = QStringLiteral("seg4040000000a1");
    const QString occId = QStringLiteral("occ4040000000a1");
    const QString expId = QStringLiteral("exp4040000000a1");

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptCreatesAndDays(fake);
    ArtworkReply missing;
    missing.status = 404;
    fake.scriptOnce(QStringLiteral("DELETE"), kTripsPath + QLatin1Char('/') + tripId, missing);
    fake.scriptOnce(QStringLiteral("DELETE"), kSegmentsPath + QLatin1Char('/') + segId, missing);
    fake.scriptOnce(QStringLiteral("DELETE"), kOccasionsPath + QLatin1Char('/') + occId, missing);
    fake.scriptOnce(QStringLiteral("DELETE"), kExpensesPath + QLatin1Char('/') + expId, missing);

    CatalogRemote remote;
    bindCatalogRemote(remote, fake, catalogs);
    saveFour(catalogs, tripId, segId, occId, expId, QStringLiteral("Gone"));
    drain(fake);

    catalogs.trips.removeTrip(tripId);
    catalogs.segments.removeSegment(segId);
    catalogs.events.removeEvent(occId);
    catalogs.expenses.removeExpense(expId);
    QVERIFY(catalogs.trips.syncMarks().tombstoned(tripId));
    QVERIFY(catalogs.segments.syncMarks().tombstoned(segId));
    QVERIFY(catalogs.events.syncMarks().tombstoned(occId));
    QVERIFY(catalogs.expenses.syncMarks().tombstoned(expId));
    drain(fake);

    QVERIFY2(!catalogs.trips.syncMarks().tombstoned(tripId), "404 left the trip tombstone");
    QVERIFY2(!catalogs.segments.syncMarks().tombstoned(segId), "404 left the segment tombstone");
    QVERIFY2(!catalogs.events.syncMarks().tombstoned(occId), "404 left the occasion tombstone");
    QVERIFY2(!catalogs.expenses.syncMarks().tombstoned(expId), "404 left the expense tombstone");

    saveFour(catalogs, QStringLiteral("trp4040000000n1"), QStringLiteral("seg4040000000n1"),
             QStringLiteral("occ4040000000n1"), QStringLiteral("exp4040000000n1"),
             QStringLiteral("Nudge"));
    drain(fake);

    QCOMPARE(fake.count(QStringLiteral("DELETE"), kTripsPath + QLatin1Char('/') + tripId), 1);
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kSegmentsPath + QLatin1Char('/') + segId), 1);
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kOccasionsPath + QLatin1Char('/') + occId), 1);
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kExpensesPath + QLatin1Char('/') + expId), 1);
}

void TstCatalogRemote::deleteServerErrorKeepsTombstone()
{
    OpenedCatalogs catalogs;
    QVERIFY(catalogs.open());
    const QString tripId = QStringLiteral("trp5000000000a1");
    const QString segId = QStringLiteral("seg5000000000a1");
    const QString occId = QStringLiteral("occ5000000000a1");
    const QString expId = QStringLiteral("exp5000000000a1");

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptCreatesAndDays(fake);
    ArtworkReply denied;
    denied.status = 500;
    fake.script(QStringLiteral("DELETE"), kTripsPath + QLatin1Char('/') + tripId, denied);
    fake.script(QStringLiteral("DELETE"), kSegmentsPath + QLatin1Char('/') + segId, denied);
    fake.script(QStringLiteral("DELETE"), kOccasionsPath + QLatin1Char('/') + occId, denied);
    fake.script(QStringLiteral("DELETE"), kExpensesPath + QLatin1Char('/') + expId, denied);

    CatalogRemote remote;
    bindCatalogRemote(remote, fake, catalogs);
    saveFour(catalogs, tripId, segId, occId, expId, QStringLiteral("Stuck"));
    drain(fake);
    catalogs.trips.removeTrip(tripId);
    catalogs.segments.removeSegment(segId);
    catalogs.events.removeEvent(occId);
    catalogs.expenses.removeExpense(expId);
    drain(fake);

    QVERIFY(catalogs.trips.syncMarks().tombstoned(tripId));
    QVERIFY(catalogs.segments.syncMarks().tombstoned(segId));
    QVERIFY(catalogs.events.syncMarks().tombstoned(occId));
    QVERIFY(catalogs.expenses.syncMarks().tombstoned(expId));

    saveFour(catalogs, QStringLiteral("trp5000000000n1"), QStringLiteral("seg5000000000n1"),
             QStringLiteral("occ5000000000n1"), QStringLiteral("exp5000000000n1"),
             QStringLiteral("Nudge"));
    drain(fake);

    QCOMPARE(fake.count(QStringLiteral("DELETE"), kTripsPath + QLatin1Char('/') + tripId), 2);
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kSegmentsPath + QLatin1Char('/') + segId), 2);
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kOccasionsPath + QLatin1Char('/') + occId), 2);
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kExpensesPath + QLatin1Char('/') + expId), 2);
    QVERIFY(catalogs.trips.syncMarks().tombstoned(tripId));
    QVERIFY(catalogs.segments.syncMarks().tombstoned(segId));
    QVERIFY(catalogs.events.syncMarks().tombstoned(occId));
    QVERIFY(catalogs.expenses.syncMarks().tombstoned(expId));
}

void TstCatalogRemote::undoDuringNotFoundDeleteIsNotDropped()
{
    OpenedCatalogs catalogs;
    QVERIFY(catalogs.open());
    const QString tripId = QStringLiteral("trpundo000000a1");
    const QString segId = QStringLiteral("segundo000000a1");
    const QString occId = QStringLiteral("occundo000000a1");
    const QString expId = QStringLiteral("expundo000000a1");

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptCreatesAndDays(fake);
    ArtworkReply missing;
    missing.status = 404;
    fake.scriptOnce(QStringLiteral("DELETE"), kTripsPath + QLatin1Char('/') + tripId, missing);
    fake.scriptOnce(QStringLiteral("DELETE"), kSegmentsPath + QLatin1Char('/') + segId, missing);
    fake.scriptOnce(QStringLiteral("DELETE"), kOccasionsPath + QLatin1Char('/') + occId, missing);
    fake.scriptOnce(QStringLiteral("DELETE"), kExpensesPath + QLatin1Char('/') + expId, missing);

    CatalogRemote remote;
    bindCatalogRemote(remote, fake, catalogs);
    saveFour(catalogs, tripId, segId, occId, expId, QStringLiteral("Keep"));
    drain(fake);
    catalogs.trips.removeTrip(tripId);
    catalogs.segments.removeSegment(segId);
    catalogs.events.removeEvent(occId);
    catalogs.expenses.removeExpense(expId);
    QVERIFY(catalogs.trips.syncMarks().tombstoned(tripId));

    saveFour(catalogs, tripId, segId, occId, expId, QStringLiteral("Keep"));
    QVERIFY(!catalogs.trips.syncMarks().tombstoned(tripId));
    QVERIFY(catalogs.trips.syncMarks().dirty(tripId));
    drain(fake);

    QVERIFY2(!catalogs.trips.syncMarks().tombstoned(tripId), "404 resurrected the trip tombstone");
    QVERIFY2(catalogs.trips.syncMarks().dirty(tripId), "404 dropped the undone trip mark");
    QCOMPARE(catalogs.trips.find(tripId).name, QStringLiteral("Keep"));
    QVERIFY2(!catalogs.segments.syncMarks().tombstoned(segId), "404 resurrected the segment tombstone");
    QVERIFY2(catalogs.segments.syncMarks().dirty(segId), "404 dropped the undone segment mark");
    QVERIFY2(!catalogs.events.syncMarks().tombstoned(occId), "404 resurrected the occasion tombstone");
    QVERIFY2(catalogs.events.syncMarks().dirty(occId), "404 dropped the undone occasion mark");
    QVERIFY2(!catalogs.expenses.syncMarks().tombstoned(expId), "404 resurrected the expense tombstone");
    QVERIFY2(catalogs.expenses.syncMarks().dirty(expId), "404 dropped the undone expense mark");
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kTripsPath + QLatin1Char('/') + tripId), 1);
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kSegmentsPath + QLatin1Char('/') + segId), 1);
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kOccasionsPath + QLatin1Char('/') + occId), 1);
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kExpensesPath + QLatin1Char('/') + expId), 1);

    saveFour(catalogs, QStringLiteral("trpundo000000n1"), QStringLiteral("segundo000000n1"),
             QStringLiteral("occundo000000n1"), QStringLiteral("expundo000000n1"),
             QStringLiteral("Nudge"));
    drain(fake);
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kTripsPath + QLatin1Char('/') + tripId), 1);
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kSegmentsPath + QLatin1Char('/') + segId), 1);
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kOccasionsPath + QLatin1Char('/') + occId), 1);
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kExpensesPath + QLatin1Char('/') + expId), 1);
    QVERIFY2(!catalogs.trips.syncMarks().tombstoned(tripId), "a later push restored the trip tombstone");
    QVERIFY2(!catalogs.segments.syncMarks().tombstoned(segId), "a later push restored the segment tombstone");
    QVERIFY2(!catalogs.events.syncMarks().tombstoned(occId), "a later push restored the occasion tombstone");
    QVERIFY2(!catalogs.expenses.syncMarks().tombstoned(expId), "a later push restored the expense tombstone");
    QCOMPARE(catalogs.trips.find(tripId).name, QStringLiteral("Keep"));
}

QTEST_MAIN(TstCatalogRemote)
#include "tst_catalog_remote.moc"
