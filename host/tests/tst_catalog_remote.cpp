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

namespace {

ArtworkReply jsonReply(int status, const QJsonObject &obj)
{
    ArtworkReply r;
    r.status = status;
    r.body = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    return r;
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

QTEST_MAIN(TstCatalogRemote)
#include "tst_catalog_remote.moc"
