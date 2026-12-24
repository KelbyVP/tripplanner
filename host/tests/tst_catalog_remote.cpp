#include "TpNoModalDialogs.h"

#include "CatalogRemote.h"
#include "conflict/ContestedSheetModel.h"
#include "store/CatalogSyncMarks.h"
#include "CurrencyConverterService.h"
#include "DayEventStore.h"
#include "ExpenseStore.h"
#include "RecordId.h"
#include "SegmentCatalogStore.h"
#include "TripCatalogStore.h"
#include "fake/FakeArtworkTransport.h"
#include "store/ScopedCatalogStore.h"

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
const QString kFactsPath = QStringLiteral("/api/tp/reference");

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
    void legacyRowsKeepLocalEditsUntilRefresh();
    void legacyMigrationLeavesExistingMarksAndRunsOnce();
    void clearIsALocalResetAndNeverDeletesOnTheServer();
    void remoteDeletesPropagateToCleanAckedRowsWithoutDeletingDirtyRows();
    void defaultWriteScopePrefersSharedMultiMemberScopeAndSupportsOverride();
    void concurrentEditConflictReportsToContestedSheetWithoutSilentClobber();
    void echoedExpenseConflictsWhenANewerRemoteBodyDiffers();
    void remoteDeleteWhileAwaitingPushEchoRemovesLocalTripAndExpense();
    void dirtyAckedRowAbsentFromRemoteIsKeptAndReportedAsDeletionConflict();
    void pulledTripScopeIsExposedForBookingScopeFallback();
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
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/tp/reference"),
                jsonReply(200, QJsonObject{{QStringLiteral("facts"), QJsonArray{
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
    bool sawCurrencyRefQuery = false;
    for (const ArtworkCall &call : fake.calls()) {
        if (call.method == QLatin1String("GET")
            && call.url.path() == QLatin1String("/api/tp/reference")) {
            const QUrlQuery q(call.url);
            if (q.queryItemValue(QStringLiteral("subject_collection")) == QLatin1String("currency")
                && q.queryItemValue(QStringLiteral("subject_id")) == QLatin1String("USD")) {
                sawCurrencyRefQuery = true;
            }
        }
    }
    QVERIFY2(sawCurrencyRefQuery, "CatalogRemote must query /api/tp/reference for currency/USD");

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
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/tp/reference"),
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
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/tp/reference"),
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

void TstCatalogRemote::legacyRowsKeepLocalEditsUntilRefresh()
{
    // Rows written through the backend with no sync_marks key: the database
    // shape from before the ledger existed.
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString tripPath = dir.filePath(QStringLiteral("trips.sqlite"));
    const QString segPath = dir.filePath(QStringLiteral("segments.sqlite"));
    const QString eventPath = dir.filePath(QStringLiteral("events.sqlite"));
    const QString expPath = dir.filePath(QStringLiteral("expenses.sqlite"));

    const QString editedId = QStringLiteral("trpedited000001");
    const QString sameId = QStringLiteral("trpsame00000001");
    const QString missId = QStringLiteral("trpmiss00000001");
    const QString goneId = QStringLiteral("trpgone00000001");
    const QString fixId = QStringLiteral("trpfixt00000001");
    const QString scratchId = QStringLiteral("scratch-trip");
    const QString segEditedId = QStringLiteral("segedited000001");
    const QString segSameId = QStringLiteral("segsame00000001");
    const QString segMissId = QStringLiteral("segmiss00000001");
    const QString occEditedId = QStringLiteral("occedited000001");
    const QString occSameId = QStringLiteral("occsame00000001");
    const QString occMissId = QStringLiteral("occmiss00000001");
    const QString expEditedId = QStringLiteral("expedited000001");
    const QString expSameId = QStringLiteral("expsame00000001");
    const QString expMissId = QStringLiteral("expmiss00000001");
    const QString oldStamp = QStringLiteral("2026-06-01 00:00:00.000Z");

    TripCatalogEntry edited;
    edited.id = editedId;
    edited.name = QStringLiteral("Coast Edited");
    edited.kind = QStringLiteral("road");
    edited.start = QDate(2026, 7, 10);
    edited.end = QDate(2026, 7, 14);
    TripCatalogEntry same = edited;
    same.id = sameId;
    same.name = QStringLiteral("Coast Same");
    TripCatalogEntry miss = edited;
    miss.id = missId;
    miss.name = QStringLiteral("Coast Offline");
    TripCatalogEntry gone = edited;
    gone.id = goneId;
    gone.name = QStringLiteral("Coast Deleted");
    TripCatalogEntry fix = edited;
    fix.id = fixId;
    fix.name = QStringLiteral("Escape Day");
    fix.kind = QStringLiteral("cruise");
    fix.fixtureKey = QStringLiteral("escape_day6");
    TripCatalogEntry scratch;
    scratch.id = scratchId;
    scratch.name = QStringLiteral("Scratch");
    scratch.kind = QStringLiteral("general");

    SegmentCatalogEntry segEdited;
    segEdited.id = segEditedId;
    segEdited.tripId = sameId;
    segEdited.kind = QStringLiteral("drive");
    segEdited.operatorName = QStringLiteral("Campervan Edited");
    SegmentCatalogEntry segSame = segEdited;
    segSame.id = segSameId;
    segSame.kind = QStringLiteral("stay");
    segSame.operatorName = QStringLiteral("Ryokan");
    SegmentCatalogEntry segMiss = segEdited;
    segMiss.id = segMissId;
    segMiss.kind = QStringLiteral("sail");
    segMiss.operatorName = QStringLiteral("Ferry");

    DayEventEntry occEdited;
    occEdited.id = occEditedId;
    occEdited.tripId = sameId;
    occEdited.date = QDate(2026, 7, 11);
    occEdited.start = QStringLiteral("09:30");
    occEdited.name = QStringLiteral("Hike Edited");
    occEdited.note = QStringLiteral("Trailhead");
    occEdited.scope = QStringLiteral("Trip");
    occEdited.kind = QStringLiteral("other");
    DayEventEntry occSame = occEdited;
    occSame.id = occSameId;
    occSame.date = QDate(2026, 7, 12);
    occSame.start = QStringLiteral("18:00");
    occSame.name = QStringLiteral("Kaiseki Dinner");
    occSame.note = QStringLiteral("Gion");
    DayEventEntry occMiss = occEdited;
    occMiss.id = occMissId;
    occMiss.date = QDate(2026, 7, 13);
    occMiss.start = QStringLiteral("12:00");
    occMiss.name = QStringLiteral("Picnic");
    occMiss.note = QStringLiteral("Park");

    ExpenseEntry expEdited;
    expEdited.id = expEditedId;
    expEdited.tripId = sameId;
    expEdited.date = QDate(2026, 7, 11);
    expEdited.amount = 18.0;
    expEdited.currency = QStringLiteral("EUR");
    expEdited.note = QStringLiteral("Churros Edited");
    ExpenseEntry expSame = expEdited;
    expSame.id = expSameId;
    expSame.date = QDate(2026, 7, 12);
    expSame.amount = 4.0;
    expSame.note = QStringLiteral("Tea");
    ExpenseEntry expMiss = expEdited;
    expMiss.id = expMissId;
    expMiss.date = QDate(2026, 7, 13);
    expMiss.amount = 20.0;
    expMiss.note = QStringLiteral("Taxi");

    {
        ScopedCatalogStore store(QStringLiteral("trips"), QStringLiteral("trips"));
        store.configure(tripPath, QStringLiteral("default"));
        QVERIFY(store.upsert(edited.id, edited.toJson()));
        QVERIFY(store.upsert(same.id, same.toJson()));
        QVERIFY(store.upsert(miss.id, miss.toJson()));
        QVERIFY(store.upsert(gone.id, gone.toJson()));
        QVERIFY(store.upsert(fix.id, fix.toJson()));
        QVERIFY(store.upsert(scratch.id, scratch.toJson()));
        bool found = false;
        store.metaValue(QStringLiteral("sync_marks"), &found);
        QVERIFY(!found);
    }
    {
        ScopedCatalogStore store(QStringLiteral("segments"), QStringLiteral("segments"));
        store.configure(segPath, QStringLiteral("default"));
        QVERIFY(store.upsert(segEdited.id, segEdited.toJson()));
        QVERIFY(store.upsert(segSame.id, segSame.toJson()));
        QVERIFY(store.upsert(segMiss.id, segMiss.toJson()));
    }
    {
        ScopedCatalogStore store(QStringLiteral("events"), QStringLiteral("events"));
        store.configure(eventPath, QStringLiteral("default"));
        QVERIFY(store.upsert(occEdited.id, occEdited.toJson()));
        QVERIFY(store.upsert(occSame.id, occSame.toJson()));
        QVERIFY(store.upsert(occMiss.id, occMiss.toJson()));
    }
    {
        ScopedCatalogStore store(QStringLiteral("expenses"), QStringLiteral("expenses"));
        store.configure(expPath, QStringLiteral("default"));
        QVERIFY(store.upsert(expEdited.id, expEdited.toJson()));
        QVERIFY(store.upsert(expSame.id, expSame.toJson()));
        QVERIFY(store.upsert(expMiss.id, expMiss.toJson()));
    }

    TripCatalogStore trips;
    trips.setStoragePath(tripPath);
    SegmentCatalogStore segments;
    segments.setStoragePath(segPath);
    DayEventStore events;
    events.setStoragePath(eventPath);
    ExpenseStore expenses;
    expenses.setStoragePath(expPath);

    // Deleted before the first refresh. The tombstone has to survive the open
    // that seeds the ledger, and the server copy must not come back.
    trips.removeTrip(goneId);
    QCOMPARE(trips.find(goneId).id, QString());

    const auto serverTrip = [&](const QString &id, const QString &name) {
        return QJsonObject{
            {QStringLiteral("id"), id},
            {QStringLiteral("name"), name},
            {QStringLiteral("type"), QStringLiteral("road")},
            {QStringLiteral("start"), QStringLiteral("2026-07-10 00:00:00.000Z")},
            {QStringLiteral("end"), QStringLiteral("2026-07-14 00:00:00.000Z")},
            {QStringLiteral("updated"), oldStamp},
        };
    };
    const auto serverSeg = [&](const QString &id, const QString &op, const QString &kind) {
        return QJsonObject{
            {QStringLiteral("id"), id},
            {QStringLiteral("trip"), sameId},
            {QStringLiteral("kind"), kind},
            {QStringLiteral("operator"), op},
            {QStringLiteral("updated"), oldStamp},
        };
    };
    const auto serverOcc = [&](const QString &id, const QString &label, const QString &note,
                                const QString &start, const QString &date) {
        return QJsonObject{
            {QStringLiteral("id"), id},
            {QStringLiteral("kind"), QStringLiteral("other")},
            {QStringLiteral("start"), start},
            {QStringLiteral("label"), label},
            {QStringLiteral("note"), note},
            {QStringLiteral("updated"), oldStamp},
            {QStringLiteral("expand"), QJsonObject{
                {QStringLiteral("day"), QJsonObject{
                    {QStringLiteral("trip"), sameId},
                    {QStringLiteral("date"), date},
                }}
            }},
        };
    };
    const auto serverExp = [&](const QString &id, double amount, const QString &note, const QString &date) {
        return QJsonObject{
            {QStringLiteral("id"), id},
            {QStringLiteral("trip"), sameId},
            {QStringLiteral("amount"), amount},
            {QStringLiteral("currency"), QStringLiteral("EUR")},
            {QStringLiteral("note"), note},
            {QStringLiteral("updated"), oldStamp},
            {QStringLiteral("expand"), QJsonObject{
                {QStringLiteral("day"), QJsonObject{
                    {QStringLiteral("trip"), sameId},
                    {QStringLiteral("date"), date},
                }}
            }},
        };
    };

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trips/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    serverTrip(editedId, QStringLiteral("Coast Server")),
                    serverTrip(sameId, QStringLiteral("Coast Same")),
                    serverTrip(goneId, QStringLiteral("Coast Deleted")),
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/segments/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    serverSeg(segEditedId, QStringLiteral("Campervan"), QStringLiteral("drive")),
                    serverSeg(segSameId, QStringLiteral("Ryokan"), QStringLiteral("stay")),
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/occasions/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    serverOcc(occEditedId, QStringLiteral("Hike"), QStringLiteral("Trailhead"),
                              QStringLiteral("09:30"), QStringLiteral("2026-07-11 00:00:00.000Z")),
                    serverOcc(occSameId, QStringLiteral("Kaiseki Dinner"), QStringLiteral("Gion"),
                              QStringLiteral("18:00"), QStringLiteral("2026-07-12 00:00:00.000Z")),
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/expenses/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    serverExp(expEditedId, 18.0, QStringLiteral("Churros"),
                              QStringLiteral("2026-07-11 00:00:00.000Z")),
                    serverExp(expSameId, 4.0, QStringLiteral("Tea"),
                              QStringLiteral("2026-07-12 00:00:00.000Z")),
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/days/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{{QStringLiteral("id"), QStringLiteral("day0000000000a1")}}
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/tp/reference"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    const QString pushStamp = QStringLiteral("2026-07-20 00:00:00.000Z");
    const auto okRow = [&](const QString &id) {
        return jsonReply(200, QJsonObject{{QStringLiteral("id"), id},
                                          {QStringLiteral("updated"), pushStamp}});
    };
    fake.script(QStringLiteral("PATCH"), QStringLiteral("/api/collections/trips/records/") + editedId,
                okRow(editedId));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/trips/records"), okRow(missId));
    fake.script(QStringLiteral("PATCH"), QStringLiteral("/api/collections/segments/records/") + segEditedId,
                okRow(segEditedId));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/segments/records"), okRow(segMissId));
    fake.script(QStringLiteral("PATCH"), QStringLiteral("/api/collections/occasions/records/") + occEditedId,
                okRow(occEditedId));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/occasions/records"), okRow(occMissId));
    fake.script(QStringLiteral("PATCH"), QStringLiteral("/api/collections/expenses/records/") + expEditedId,
                okRow(expEditedId));
    fake.script(QStringLiteral("POST"), QStringLiteral("/api/collections/expenses/records"), okRow(expMissId));
    fake.script(QStringLiteral("DELETE"), QStringLiteral("/api/collections/trips/records/") + editedId,
                jsonReply(204, QJsonObject{}));
    fake.script(QStringLiteral("DELETE"), QStringLiteral("/api/collections/trips/records/") + goneId,
                jsonReply(204, QJsonObject{}));

    CatalogRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://tp.test"));
    remote.setBearerFallback([] { return QStringLiteral("jwt-onboard-token"); });
    remote.setScopeFallback([] { return QStringLiteral("scope0000000001"); });
    remote.bindStores(&trips, &segments, &events, &expenses);

    bool refreshed = false;
    remote.refresh([&](bool ok, const QString &err) {
        QVERIFY2(ok, qPrintable(err));
        refreshed = true;
    });
    drain(fake);
    QVERIFY(refreshed);

    QCOMPARE(trips.find(editedId).name, QStringLiteral("Coast Edited"));
    QCOMPARE(segments.forTrip(sameId).size(), 3);
    QString segOp;
    for (const SegmentCatalogEntry &s : segments.forTrip(sameId)) {
        if (s.id == segEditedId)
            segOp = s.operatorName;
    }
    QCOMPARE(segOp, QStringLiteral("Campervan Edited"));
    const QVector<DayEventEntry> hike = events.forDate(QDate(2026, 7, 11), sameId);
    QCOMPARE(hike.size(), 1);
    QCOMPARE(hike.first().name, QStringLiteral("Hike Edited"));
    QCOMPARE(expenses.forTrip(sameId).size(), 3);
    QString expNote;
    for (const ExpenseEntry &ex : expenses.forTrip(sameId)) {
        if (ex.id == expEditedId)
            expNote = ex.note;
    }
    QCOMPARE(expNote, QStringLiteral("Churros Edited"));

    const QString tripPatch = QStringLiteral("/api/collections/trips/records/") + editedId;
    const QString segPatch = QStringLiteral("/api/collections/segments/records/") + segEditedId;
    const QString occPatch = QStringLiteral("/api/collections/occasions/records/") + occEditedId;
    const QString expPatch = QStringLiteral("/api/collections/expenses/records/") + expEditedId;
    QCOMPARE(fake.count(QStringLiteral("PATCH"), tripPatch), 1);
    QCOMPARE(QJsonDocument::fromJson(bodyOf(fake, QStringLiteral("PATCH"), tripPatch))
                 .object().value(QStringLiteral("name")).toString(),
             QStringLiteral("Coast Edited"));
    QCOMPARE(fake.count(QStringLiteral("PATCH"), segPatch), 1);
    QCOMPARE(QJsonDocument::fromJson(bodyOf(fake, QStringLiteral("PATCH"), segPatch))
                 .object().value(QStringLiteral("operator")).toString(),
             QStringLiteral("Campervan Edited"));
    QCOMPARE(fake.count(QStringLiteral("PATCH"), occPatch), 1);
    QCOMPARE(QJsonDocument::fromJson(bodyOf(fake, QStringLiteral("PATCH"), occPatch))
                 .object().value(QStringLiteral("label")).toString(),
             QStringLiteral("Hike Edited"));
    QCOMPARE(fake.count(QStringLiteral("PATCH"), expPatch), 1);
    QCOMPARE(QJsonDocument::fromJson(bodyOf(fake, QStringLiteral("PATCH"), expPatch))
                 .object().value(QStringLiteral("note")).toString(),
             QStringLiteral("Churros Edited"));

    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/trips/records")), 1);
    QCOMPARE(QJsonDocument::fromJson(bodyOf(fake, QStringLiteral("POST"),
                                           QStringLiteral("/api/collections/trips/records")))
                 .object().value(QStringLiteral("id")).toString(),
             missId);
    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/segments/records")), 1);
    QCOMPARE(QJsonDocument::fromJson(bodyOf(fake, QStringLiteral("POST"),
                                           QStringLiteral("/api/collections/segments/records")))
                 .object().value(QStringLiteral("id")).toString(),
             segMissId);
    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/occasions/records")), 1);
    QCOMPARE(QJsonDocument::fromJson(bodyOf(fake, QStringLiteral("POST"),
                                           QStringLiteral("/api/collections/occasions/records")))
                 .object().value(QStringLiteral("id")).toString(),
             occMissId);
    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/expenses/records")), 1);
    QCOMPARE(QJsonDocument::fromJson(bodyOf(fake, QStringLiteral("POST"),
                                           QStringLiteral("/api/collections/expenses/records")))
                 .object().value(QStringLiteral("id")).toString(),
             expMissId);

    QVERIFY(!trips.syncMarks().dirty(sameId));
    QVERIFY(trips.syncMarks().acked(sameId));
    QVERIFY(!segments.syncMarks().dirty(segSameId));
    QVERIFY(segments.syncMarks().acked(segSameId));
    QVERIFY(!events.syncMarks().dirty(occSameId));
    QVERIFY(events.syncMarks().acked(occSameId));
    QVERIFY(!expenses.syncMarks().dirty(expSameId));
    QVERIFY(expenses.syncMarks().acked(expSameId));
    QCOMPARE(fake.count(QStringLiteral("PATCH"),
                        QStringLiteral("/api/collections/trips/records/") + sameId), 0);
    QCOMPARE(fake.count(QStringLiteral("PATCH"),
                        QStringLiteral("/api/collections/segments/records/") + segSameId), 0);
    QCOMPARE(fake.count(QStringLiteral("PATCH"),
                        QStringLiteral("/api/collections/occasions/records/") + occSameId), 0);
    QCOMPARE(fake.count(QStringLiteral("PATCH"),
                        QStringLiteral("/api/collections/expenses/records/") + expSameId), 0);

    QCOMPARE(trips.find(fixId).name, QStringLiteral("Escape Day"));
    QCOMPARE(trips.find(fixId).fixtureKey, QStringLiteral("escape_day6"));
    QVERIFY(!trips.syncMarks().dirty(fixId));
    QCOMPARE(trips.find(scratchId).name, QStringLiteral("Scratch"));
    QVERIFY(!trips.syncMarks().dirty(scratchId));
    QCOMPARE(fake.count(QStringLiteral("POST"), QStringLiteral("/api/collections/trips/records/") + fixId), 0);
    QCOMPARE(fake.count(QStringLiteral("PATCH"), QStringLiteral("/api/collections/trips/records/") + fixId), 0);
    QCOMPARE(fake.count(QStringLiteral("POST"),
                        QStringLiteral("/api/collections/trips/records/") + scratchId), 0);

    QCOMPARE(trips.find(goneId).id, QString());
    QVERIFY(trips.syncMarks().tombstoned(goneId));

    bool versionFound = false;
    QString version;
    {
        ScopedCatalogStore probe(QStringLiteral("trips"), QStringLiteral("trips"));
        probe.configure(tripPath, QStringLiteral("default"));
        version = probe.metaValue(QStringLiteral("sync_marks_v"), &versionFound);
    }
    QVERIFY(versionFound);
    QCOMPARE(version, QStringLiteral("1"));

    trips.removeTrip(editedId);
    drain(fake);
    QCOMPARE(trips.find(editedId).id, QString());
    QVERIFY(trips.syncMarks().tombstoned(editedId));

    TripCatalogStore again;
    again.setStoragePath(tripPath);
    QCOMPARE(again.find(editedId).id, QString());
    QCOMPARE(again.find(goneId).id, QString());
    QVERIFY(again.syncMarks().tombstoned(editedId));
    QVERIFY(again.syncMarks().tombstoned(goneId));
    QVERIFY(!again.syncMarks().dirty(editedId));
    QVERIFY(!again.syncMarks().dirty(goneId));
    QCOMPARE(again.find(sameId).name, QStringLiteral("Coast Same"));
    QVERIFY(again.syncMarks().acked(sameId));
    QVERIFY(!again.syncMarks().dirty(sameId));
    QCOMPARE(again.find(fixId).fixtureKey, QStringLiteral("escape_day6"));
    QCOMPARE(again.find(scratchId).name, QStringLiteral("Scratch"));
    QVERIFY(!again.syncMarks().dirty(fixId));
    QVERIFY(!again.syncMarks().dirty(scratchId));

    // The server now echoes the rows this device just created.
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trips/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    serverTrip(editedId, QStringLiteral("Coast Server")),
                    serverTrip(sameId, QStringLiteral("Coast Same")),
                    serverTrip(goneId, QStringLiteral("Coast Deleted")),
                    serverTrip(missId, QStringLiteral("Coast Offline")),
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/segments/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    serverSeg(segEditedId, QStringLiteral("Campervan"), QStringLiteral("drive")),
                    serverSeg(segSameId, QStringLiteral("Ryokan"), QStringLiteral("stay")),
                    serverSeg(segMissId, QStringLiteral("Ferry"), QStringLiteral("sail")),
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/occasions/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    serverOcc(occEditedId, QStringLiteral("Hike"), QStringLiteral("Trailhead"),
                              QStringLiteral("09:30"), QStringLiteral("2026-07-11 00:00:00.000Z")),
                    serverOcc(occSameId, QStringLiteral("Kaiseki Dinner"), QStringLiteral("Gion"),
                              QStringLiteral("18:00"), QStringLiteral("2026-07-12 00:00:00.000Z")),
                    serverOcc(occMissId, QStringLiteral("Picnic"), QStringLiteral("Park"),
                              QStringLiteral("12:00"), QStringLiteral("2026-07-13 00:00:00.000Z")),
                }}}));
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/expenses/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    serverExp(expEditedId, 18.0, QStringLiteral("Churros"),
                              QStringLiteral("2026-07-11 00:00:00.000Z")),
                    serverExp(expSameId, 4.0, QStringLiteral("Tea"),
                              QStringLiteral("2026-07-12 00:00:00.000Z")),
                    serverExp(expMissId, 20.0, QStringLiteral("Taxi"),
                              QStringLiteral("2026-07-13 00:00:00.000Z")),
                }}}));
    remote.bindStores(&again, &segments, &events, &expenses);
    bool againRefreshed = false;
    remote.refresh([&](bool ok, const QString &err) {
        QVERIFY2(ok, qPrintable(err));
        againRefreshed = true;
    });
    drain(fake);
    QVERIFY(againRefreshed);
    QCOMPARE(again.find(editedId).id, QString());
    QCOMPARE(again.find(goneId).id, QString());
    QVERIFY(again.syncMarks().tombstoned(editedId));
    QVERIFY(again.syncMarks().tombstoned(goneId));
    QCOMPARE(again.find(sameId).name, QStringLiteral("Coast Same"));
    QCOMPARE(again.find(missId).name, QStringLiteral("Coast Offline"));
}

void TstCatalogRemote::legacyMigrationLeavesExistingMarksAndRunsOnce()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    const QString keptId = QStringLiteral("trpkept00000001");
    const QString freshId = QStringLiteral("trpfresh0000001");
    const QString laterId = QStringLiteral("trplater0000001");
    const QString fixId = QStringLiteral("trpfixt00000002");
    const QString scratchId = QStringLiteral("not-pb");
    const auto row = [](const QString &id) {
        return QJsonObject{{QStringLiteral("id"), id}, {QStringLiteral("name"), QStringLiteral("N")}};
    };

    ScopedCatalogStore store(QStringLiteral("trips"), QStringLiteral("trips"));
    store.configure(dir.filePath(QStringLiteral("marks.sqlite")), QStringLiteral("default"));
    QVERIFY(store.upsert(keptId, row(keptId)));
    QVERIFY(store.upsert(freshId, row(freshId)));
    QVERIFY(store.upsert(fixId, row(fixId)));
    QVERIFY(store.upsert(scratchId, row(scratchId)));

    CatalogSyncMarks marks(store);
    QCOMPARE(marks.noteLocal(keptId), 1);
    marks.migrateLegacyRows({QString(), keptId, freshId, fixId, scratchId}, {fixId});

    QVERIFY(marks.dirty(keptId));
    QVERIFY(!marks.legacy(keptId));
    QVERIFY(!marks.acked(keptId));
    QCOMPARE(marks.generation(keptId), 1);
    QVERIFY(marks.legacy(freshId));
    QVERIFY(!marks.dirty(freshId));
    QVERIFY(!marks.legacy(fixId));
    QVERIFY(!marks.dirty(fixId));
    QVERIFY(!marks.legacy(scratchId));
    QVERIFY(!marks.dirty(scratchId));

    marks.resolveLegacySeen(QString(), true, QStringLiteral("stamp"));
    marks.resolveLegacyMissing(QString());
    marks.resolveLegacySeen(keptId, false, QStringLiteral("stamp"));
    marks.resolveLegacyMissing(keptId);
    QVERIFY(marks.dirty(keptId));
    QVERIFY(!marks.acked(keptId));
    QCOMPARE(marks.generation(keptId), 1);

    const int tombGen = marks.noteTombstone(freshId);
    QVERIFY(tombGen > 0);
    QVERIFY(marks.tombstoned(freshId));
    QVERIFY(!marks.legacy(freshId));
    QVERIFY(!marks.dirty(freshId));
    marks.resolveLegacySeen(freshId, false, QStringLiteral("stamp"));
    marks.resolveLegacyMissing(freshId);
    QVERIFY(marks.tombstoned(freshId));
    QVERIFY(!marks.dirty(freshId));
    QVERIFY(!marks.acked(freshId));

    QVERIFY(store.upsert(laterId, row(laterId)));
    marks.migrateLegacyRows({laterId, freshId}, {});
    QVERIFY(!marks.legacy(laterId));
    QVERIFY(!marks.dirty(laterId));
    QVERIFY(marks.tombstoned(freshId));

    marks.clear();
    bool found = false;
    QCOMPARE(store.metaValue(QStringLiteral("sync_marks_v"), &found), QStringLiteral("1"));
    QVERIFY(found);
    QVERIFY(!marks.tombstoned(freshId));
    QVERIFY(!marks.legacy(freshId));

    ScopedCatalogStore skipped(QStringLiteral("trips"), QStringLiteral("trips"));
    skipped.configure(dir.filePath(QStringLiteral("skipped.sqlite")), QStringLiteral("other"));
    QVERIFY(skipped.upsert(fixId, row(fixId)));
    QVERIFY(skipped.upsert(scratchId, row(scratchId)));
    CatalogSyncMarks skippedMarks(skipped);
    skippedMarks.migrateLegacyRows({QString(), fixId, scratchId}, {fixId});
    QVERIFY(!skippedMarks.legacy(fixId));
    QVERIFY(!skippedMarks.legacy(scratchId));
    QVERIFY(!skippedMarks.dirty(fixId));
    bool skippedVersion = false;
    QCOMPARE(skipped.metaValue(QStringLiteral("sync_marks_v"), &skippedVersion), QStringLiteral("1"));
    QVERIFY(skippedVersion);
}

void TstCatalogRemote::clearIsALocalResetAndNeverDeletesOnTheServer()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    TripCatalogStore trips;
    trips.setStoragePath(dir.filePath(QStringLiteral("trips.sqlite")));
    trips.clear();

    const QString tripId = QStringLiteral("trp000000000051");
    TripCatalogEntry trip;
    trip.id = tripId;
    trip.name = QStringLiteral("Pacific Coast");
    trip.kind = QStringLiteral("road");
    trip.start = QDate(2026, 7, 10);
    trip.end = QDate(2026, 7, 14);
    trips.saveTrip(trip);
    trips.removeTrip(tripId);
    QCOMPARE(trips.syncMarks().tombstones(), QStringList{tripId});

    trips.clear();
    QVERIFY(trips.syncMarks().tombstones().isEmpty());

    FakeArtworkTransport fake;
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/trips/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{QJsonObject{
                    {QStringLiteral("id"), tripId},
                    {QStringLiteral("name"), QStringLiteral("Pacific Coast")},
                    {QStringLiteral("type"), QStringLiteral("road")},
                    {QStringLiteral("start"), QStringLiteral("2026-07-10 00:00:00.000Z")},
                    {QStringLiteral("end"), QStringLiteral("2026-07-14 00:00:00.000Z")},
                    {QStringLiteral("updated"), QStringLiteral("2026-07-10 00:00:03.000Z")},
                }}}}));
    CatalogRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://tp.test"));
    remote.setBearerFallback([] { return QStringLiteral("jwt-onboard-token"); });
    remote.setScopeFallback([] { return QStringLiteral("scope0000000001"); });
    remote.bindStores(&trips, nullptr, nullptr);

    bool refreshed = false;
    remote.refresh([&](bool ok, const QString &err) {
        QVERIFY2(ok, qPrintable(err));
        refreshed = true;
    });
    QTRY_VERIFY(refreshed);

    QCOMPARE(trips.find(tripId).name, QStringLiteral("Pacific Coast"));
    QCOMPARE(fake.count(QStringLiteral("DELETE"),
                        QStringLiteral("/api/collections/trips/records/") + tripId), 0);
}

void TstCatalogRemote::remoteDeletesPropagateToCleanAckedRowsWithoutDeletingDirtyRows()
{
    OpenedCatalogs catalogs;
    QVERIFY(catalogs.open());

    const QString keepTripId = QStringLiteral("trprem0000000k1");
    const QString goneTripId = QStringLiteral("trprem0000000g1");
    const QString dirtyTripId = QStringLiteral("trprem0000000d1");
    const QString goneExpId = QStringLiteral("exprem0000000g1");

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptCreatesAndDays(fake);
    scriptFacts(fake);

    CatalogRemote remote;
    bindCatalogRemote(remote, fake, catalogs);

    TripCatalogEntry keepTrip;
    keepTrip.id = keepTripId;
    keepTrip.name = QStringLiteral("Keep Trip");
    keepTrip.kind = QStringLiteral("road");
    keepTrip.start = QDate(2026, 7, 10);
    keepTrip.end = QDate(2026, 7, 14);
    catalogs.trips.saveTrip(keepTrip);

    TripCatalogEntry goneTrip = keepTrip;
    goneTrip.id = goneTripId;
    goneTrip.name = QStringLiteral("Deleted On Phone");
    catalogs.trips.saveTrip(goneTrip);

    TripCatalogEntry dirtyTrip = keepTrip;
    dirtyTrip.id = dirtyTripId;
    dirtyTrip.name = QStringLiteral("Edited Offline");
    catalogs.trips.saveTrip(dirtyTrip);

    ExpenseEntry goneExp;
    goneExp.id = goneExpId;
    goneExp.tripId = keepTripId;
    goneExp.date = QDate(2026, 7, 11);
    goneExp.amount = 24.0;
    goneExp.currency = QStringLiteral("EUR");
    goneExp.note = QStringLiteral("Deleted Lunch");
    catalogs.expenses.saveExpense(goneExp);
    drain(fake);

    QVERIFY(catalogs.trips.syncMarks().acked(goneTripId));
    QVERIFY(catalogs.expenses.syncMarks().acked(goneExpId));
    QVERIFY(catalogs.trips.syncMarks().awaitingEcho(goneTripId));

    // Initial pull echoes all four rows so they transition from awaitingEcho to clean synced.
    fake.script(QStringLiteral("GET"), kTripsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    tripRow(keepTripId, QStringLiteral("Keep Trip")),
                    tripRow(goneTripId, QStringLiteral("Deleted On Phone")),
                    tripRow(dirtyTripId, QStringLiteral("Edited Offline"))}}}));
    fake.script(QStringLiteral("GET"), kSegmentsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), kOccasionsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    QJsonObject echoedExp = expenseRow(goneExpId, keepTripId, QStringLiteral("Deleted Lunch"));
    echoedExp.insert(QStringLiteral("amount"), 24.0);
    fake.script(QStringLiteral("GET"), kExpensesPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{echoedExp}}}));
    bool initialEchoed = false;
    remote.refresh([&](bool ok, const QString &err) {
        QVERIFY2(ok, qPrintable(err));
        initialEchoed = true;
    });
    drain(fake);
    QVERIFY(initialEchoed);
    QVERIFY(!catalogs.trips.syncMarks().awaitingEcho(goneTripId));
    QVERIFY(!catalogs.expenses.syncMarks().awaitingEcho(goneExpId));

    // Mark dirtyTrip locally dirty while holding delivery so it stays dirty during refresh.
    dirtyTrip.name = QStringLiteral("Edited Locally Before Pull");
    catalogs.trips.saveTrip(dirtyTrip);
    QVERIFY(catalogs.trips.syncMarks().dirty(dirtyTripId));

    // Remote list returns ONLY keepTripId (goneTripId and goneExpId were deleted remotely).
    fake.script(QStringLiteral("GET"), kTripsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    tripRow(keepTripId, QStringLiteral("Keep Trip"))}}}));
    fake.script(QStringLiteral("GET"), kSegmentsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), kOccasionsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), kExpensesPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("PATCH"), kTripsPath + QLatin1Char('/') + dirtyTripId,
                jsonReply(200, QJsonObject{{QStringLiteral("id"), dirtyTripId}}));

    bool refreshed = false;
    remote.refresh([&](bool ok, const QString &err) {
        QVERIFY2(ok, qPrintable(err));
        refreshed = true;
    });
    drain(fake);
    QVERIFY(refreshed);

    // Clean acked rows absent from server were deleted locally without emitting DELETEs back.
    QCOMPARE(catalogs.trips.find(goneTripId).id, QString());
    QCOMPARE(catalogs.expenses.forTrip(keepTripId).size(), 0);
    QVERIFY(!catalogs.trips.syncMarks().tombstoned(goneTripId));
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kTripsPath + QLatin1Char('/') + goneTripId), 0);
    // Dirty local row was preserved, not deleted.
    QCOMPARE(catalogs.trips.find(dirtyTripId).name, QStringLiteral("Edited Locally Before Pull"));
    QCOMPARE(catalogs.trips.find(keepTripId).name, QStringLiteral("Keep Trip"));
}

void TstCatalogRemote::defaultWriteScopePrefersSharedMultiMemberScopeAndSupportsOverride()
{
    OpenedCatalogs catalogs;
    QVERIFY(catalogs.open());

    FakeArtworkTransport fake;
    QJsonArray scopeItems;
    scopeItems.append(QJsonObject{
        {QStringLiteral("id"), QStringLiteral("scp_personal_01")},
        {QStringLiteral("label"), QStringLiteral("Kelby Personal")},
        {QStringLiteral("members"), QJsonArray{QStringLiteral("u1")}},
        {QStringLiteral("owners"), QJsonArray{QStringLiteral("u1")}},
    });
    scopeItems.append(QJsonObject{
        {QStringLiteral("id"), QStringLiteral("scp_shared_trip")},
        {QStringLiteral("label"), QStringLiteral("Alaska Group")},
        {QStringLiteral("members"), QJsonArray{QStringLiteral("u1"), QStringLiteral("u2"), QStringLiteral("u3")}},
        {QStringLiteral("editors"), QJsonArray{QStringLiteral("u1"), QStringLiteral("u2")}},
    });
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/scopes/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), scopeItems}}));
    fake.script(QStringLiteral("POST"), kTripsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("id"), QStringLiteral("trpscp000000001")}}));

    CatalogRemote remote;
    remote.setTransport(&fake);
    remote.setBaseUrl(QStringLiteral("http://tp.test"));
    remote.setBearerFallback([] { return QStringLiteral("jwt-scope-token"); });
    remote.setPersonalScopeHint([] { return QStringLiteral("scp_personal_01"); });
    remote.bindStores(&catalogs.trips, &catalogs.segments, &catalogs.events, &catalogs.expenses);

    TripCatalogEntry sharedTrip;
    sharedTrip.id = QStringLiteral("trpscp000000001");
    sharedTrip.name = QStringLiteral("Shared Alaska");
    sharedTrip.kind = QStringLiteral("cruise");
    sharedTrip.start = QDate(2026, 8, 1);
    sharedTrip.end = QDate(2026, 8, 8);
    catalogs.trips.saveTrip(sharedTrip);

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kTripsPath), 1);
    const QJsonObject firstPost = QJsonDocument::fromJson(
                                      bodyOf(fake, QStringLiteral("POST"), kTripsPath))
                                      .object();
    QCOMPARE(firstPost.value(QStringLiteral("scope")).toString(),
             QStringLiteral("scp_shared_trip"));
    QCOMPARE(remote.availableScopes().size(), 2);

    // Explicit active write scope override takes precedence immediately.
    remote.setActiveWriteScope(QStringLiteral("scp_personal_01"));
    QCOMPARE(remote.activeWriteScope(), QStringLiteral("scp_personal_01"));
    TripCatalogEntry soloTrip = sharedTrip;
    soloTrip.id = QStringLiteral("trpscp000000002");
    soloTrip.name = QStringLiteral("Solo Errand");
    fake.script(QStringLiteral("POST"), kTripsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("id"), soloTrip.id}}));
    catalogs.trips.saveTrip(soloTrip);

    QTRY_COMPARE(fake.count(QStringLiteral("POST"), kTripsPath), 2);
    const QJsonObject secondPost = QJsonDocument::fromJson(
                                       bodyOf(fake, QStringLiteral("POST"), kTripsPath))
                                       .object();
    QCOMPARE(secondPost.value(QStringLiteral("scope")).toString(),
             QStringLiteral("scp_personal_01"));
}

void TstCatalogRemote::concurrentEditConflictReportsToContestedSheetWithoutSilentClobber()
{
    OpenedCatalogs catalogs;
    QVERIFY(catalogs.open());

    ContestedSheetModel sheet;
    ContestedSheetModel::install(&sheet);
    struct SheetGuard {
        ~SheetGuard() { ContestedSheetModel::install(nullptr); }
    } guard;

    const QString tripId = QStringLiteral("trpcnf000000001");
    const QString expId = QStringLiteral("expcnf000000001");
    const QString baseStamp = QStringLiteral("2026-07-10 00:00:01.000Z");
    const QString remoteStamp = QStringLiteral("2026-07-10 00:00:09.000Z");

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    fake.script(QStringLiteral("GET"), QStringLiteral("/api/collections/days/records"),
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{{QStringLiteral("id"), QStringLiteral("daycnf000000001")}}}}}));
    fake.script(QStringLiteral("POST"), kExpensesPath,
                jsonReply(200, QJsonObject{{QStringLiteral("id"), expId},
                                           {QStringLiteral("updated"), baseStamp}}));
    fake.script(QStringLiteral("PATCH"), kExpensesPath + QLatin1Char('/') + expId,
                jsonReply(200, QJsonObject{{QStringLiteral("id"), expId},
                                           {QStringLiteral("updated"), remoteStamp}}));
    scriptFacts(fake);

    CatalogRemote remote;
    bindCatalogRemote(remote, fake, catalogs);

    ExpenseEntry ex;
    ex.id = expId;
    ex.tripId = tripId;
    ex.date = QDate(2026, 7, 11);
    ex.amount = 30.0;
    ex.currency = QStringLiteral("EUR");
    ex.note = QStringLiteral("Baseline Tapas");
    catalogs.expenses.saveExpense(ex);
    drain(fake);
    QCOMPARE(fake.count(QStringLiteral("POST"), kExpensesPath), 1);

    // Local traveler edits offline (autoDeliver=false holds any outbound PATCH, or test pull while dirty):
    // Disconnect transport endpoint simulation by editing while refresh delivers a newer remote version.
    ex.amount = 45.0;
    ex.note = QStringLiteral("Local Edited Tapas");
    catalogs.expenses.saveExpense(ex);
    // Notice autoDeliver is false so the queued PATCH hasn't completed; now server has a concurrent edit!
    fake.script(QStringLiteral("GET"), kTripsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), kSegmentsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), kOccasionsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), kExpensesPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                    QJsonObject{
                        {QStringLiteral("id"), expId},
                        {QStringLiteral("trip"), tripId},
                        {QStringLiteral("amount"), 60.0},
                        {QStringLiteral("currency"), QStringLiteral("EUR")},
                        {QStringLiteral("note"), QStringLiteral("Remote CoTraveler Tapas")},
                        {QStringLiteral("updated"), remoteStamp},
                        {QStringLiteral("updated_by"), QStringLiteral("Jill")},
                        {QStringLiteral("expand"), QJsonObject{
                            {QStringLiteral("day"), QJsonObject{
                                {QStringLiteral("trip"), tripId},
                                {QStringLiteral("date"), QStringLiteral("2026-07-11 00:00:00.000Z")},
                            }}
                        }}
                    }
                }}}));

    // Bind a second CatalogRemote against the same dirty store to exercise pull + pre-PATCH conflict detection cleanly.
    FakeArtworkTransport pullFake;
    pullFake.script(QStringLiteral("GET"), kTripsPath,
                    jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    pullFake.script(QStringLiteral("GET"), kSegmentsPath,
                    jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    pullFake.script(QStringLiteral("GET"), kOccasionsPath,
                    jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    pullFake.script(QStringLiteral("GET"), kExpensesPath,
                    jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                        QJsonObject{
                            {QStringLiteral("id"), expId},
                            {QStringLiteral("trip"), tripId},
                            {QStringLiteral("amount"), 60.0},
                            {QStringLiteral("currency"), QStringLiteral("EUR")},
                            {QStringLiteral("note"), QStringLiteral("Remote CoTraveler Tapas")},
                            {QStringLiteral("updated"), remoteStamp},
                            {QStringLiteral("updated_by"), QStringLiteral("Jill")},
                            {QStringLiteral("expand"), QJsonObject{
                                {QStringLiteral("day"), QJsonObject{
                                    {QStringLiteral("trip"), tripId},
                                    {QStringLiteral("date"), QStringLiteral("2026-07-11 00:00:00.000Z")},
                                }}
                            }}
                        }
                    }}}));
    scriptFacts(pullFake);

    CatalogRemote conflictRemote;
    bindCatalogRemote(conflictRemote, pullFake, catalogs);
    bool refreshed = false;
    conflictRemote.refresh([&](bool ok, const QString &err) {
        QVERIFY2(ok, qPrintable(err));
        refreshed = true;
    });
    QTRY_VERIFY(refreshed);

    // Must report conflict to ContestedSheetModel, hold PATCH, and preserve local dirty value!
    QVERIFY(sheet.hasContest());
    QVERIFY(sheet.contestedFields().contains(QStringLiteral("amount")));
    QVERIFY(sheet.contestedFields().contains(QStringLiteral("note")));
    QCOMPARE(sheet.versions(QStringLiteral("note")).size(), 2);
    QCOMPARE(catalogs.expenses.forTrip(tripId).first().note, QStringLiteral("Local Edited Tapas"));
    QCOMPARE(pullFake.count(QStringLiteral("PATCH"), kExpensesPath + QLatin1Char('/') + expId), 0);
}

void TstCatalogRemote::echoedExpenseConflictsWhenANewerRemoteBodyDiffers()
{
    OpenedCatalogs catalogs;
    QVERIFY(catalogs.open());

    ContestedSheetModel sheet;
    ContestedSheetModel::install(&sheet);
    struct SheetGuard {
        ~SheetGuard() { ContestedSheetModel::install(nullptr); }
    } guard;

    const QString tripId = QStringLiteral("trpecho00000001");
    const QString expId = QStringLiteral("expecho00000001");
    const QString baseStamp = QStringLiteral("2026-07-10 00:00:01.000Z");
    const QString remoteStamp = QStringLiteral("2026-07-10 00:00:09.000Z");

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    fake.script(QStringLiteral("POST"), kExpensesPath,
                jsonReply(200, QJsonObject{{QStringLiteral("id"), expId},
                                           {QStringLiteral("updated"), baseStamp}}));
    scriptFacts(fake);

    CatalogRemote remote;
    bindCatalogRemote(remote, fake, catalogs);

    ExpenseEntry ex;
    ex.id = expId;
    ex.tripId = tripId;
    ex.date = QDate(2026, 7, 11);
    ex.amount = 30.0;
    ex.currency = QStringLiteral("EUR");
    ex.note = QStringLiteral("Baseline Tapas");
    catalogs.expenses.saveExpense(ex);
    drain(fake);
    QCOMPARE(fake.count(QStringLiteral("POST"), kExpensesPath), 1);
    QVERIFY(!catalogs.expenses.syncMarks().dirty(expId));
    QVERIFY(catalogs.expenses.syncMarks().awaitingEcho(expId));

    FakeArtworkTransport pullFake;
    pullFake.script(QStringLiteral("GET"), kTripsPath,
                    jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    pullFake.script(QStringLiteral("GET"), kSegmentsPath,
                    jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    pullFake.script(QStringLiteral("GET"), kOccasionsPath,
                    jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    pullFake.script(QStringLiteral("GET"), kExpensesPath,
                    jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{
                        QJsonObject{
                            {QStringLiteral("id"), expId},
                            {QStringLiteral("trip"), tripId},
                            {QStringLiteral("amount"), 60.0},
                            {QStringLiteral("currency"), QStringLiteral("EUR")},
                            {QStringLiteral("note"), QStringLiteral("Remote CoTraveler Tapas")},
                            {QStringLiteral("updated"), remoteStamp},
                            {QStringLiteral("updated_by"), QStringLiteral("Jill")},
                            {QStringLiteral("expand"), QJsonObject{
                                {QStringLiteral("day"), QJsonObject{
                                    {QStringLiteral("trip"), tripId},
                                    {QStringLiteral("date"), QStringLiteral("2026-07-11 00:00:00.000Z")},
                                }}
                            }}
                        }
                    }}}));
    scriptFacts(pullFake);

    CatalogRemote conflictRemote;
    bindCatalogRemote(conflictRemote, pullFake, catalogs);
    bool refreshed = false;
    conflictRemote.refresh([&](bool ok, const QString &err) {
        QVERIFY2(ok, qPrintable(err));
        refreshed = true;
    });
    QTRY_VERIFY(refreshed);

    QVERIFY(sheet.hasContest());
    QVERIFY(sheet.contestedFields().contains(QStringLiteral("note")));
    QCOMPARE(catalogs.expenses.forTrip(tripId).first().note, QStringLiteral("Baseline Tapas"));
    QCOMPARE(pullFake.count(QStringLiteral("PATCH"), kExpensesPath + QLatin1Char('/') + expId), 0);
}

void TstCatalogRemote::remoteDeleteWhileAwaitingPushEchoRemovesLocalTripAndExpense()
{
    OpenedCatalogs catalogs;
    QVERIFY(catalogs.open());

    const QString tripId = QStringLiteral("trpawt0000000a1");
    const QString expId = QStringLiteral("expawt0000000e1");
    QVERIFY(isPbRecordId(tripId));
    QVERIFY(isPbRecordId(expId));

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    scriptCreatesAndDays(fake);
    scriptFacts(fake);

    CatalogRemote remote;
    bindCatalogRemote(remote, fake, catalogs);

    TripCatalogEntry trip;
    trip.id = tripId;
    trip.name = QStringLiteral("Awaiting Echo Trip");
    trip.kind = QStringLiteral("road");
    trip.start = QDate(2026, 7, 10);
    trip.end = QDate(2026, 7, 14);
    catalogs.trips.saveTrip(trip);

    ExpenseEntry exp;
    exp.id = expId;
    exp.tripId = tripId;
    exp.date = QDate(2026, 7, 11);
    exp.amount = 18.0;
    exp.currency = QStringLiteral("EUR");
    exp.note = QStringLiteral("Awaiting Echo Lunch");
    catalogs.expenses.saveExpense(exp);
    drain(fake);

    QCOMPARE(fake.count(QStringLiteral("POST"), kTripsPath), 1);
    QCOMPARE(fake.count(QStringLiteral("POST"), kExpensesPath), 1);
    QVERIFY(catalogs.trips.syncMarks().acked(tripId));
    QVERIFY(catalogs.expenses.syncMarks().acked(expId));
    QVERIFY(catalogs.trips.syncMarks().awaitingEcho(tripId));
    QVERIFY(catalogs.expenses.syncMarks().awaitingEcho(expId));

    // Server deleted both rows before this device's first pull echoed them back.
    fake.script(QStringLiteral("GET"), kTripsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), kSegmentsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), kOccasionsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), kExpensesPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    scriptFacts(fake);

    bool refreshed = false;
    remote.refresh([&](bool ok, const QString &err) {
        QVERIFY2(ok, qPrintable(err));
        refreshed = true;
    });
    drain(fake);
    QVERIFY(refreshed);

    QCOMPARE(catalogs.trips.find(tripId).id, QString());
    QCOMPARE(catalogs.expenses.forTrip(tripId).size(), 0);
    QVERIFY(!catalogs.trips.syncMarks().awaitingEcho(tripId));
    QVERIFY(!catalogs.trips.syncMarks().acked(tripId));
    QVERIFY(!catalogs.expenses.syncMarks().awaitingEcho(expId));
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kTripsPath + QLatin1Char('/') + tripId), 0);
    QCOMPARE(fake.count(QStringLiteral("DELETE"), kExpensesPath + QLatin1Char('/') + expId), 0);
}

void TstCatalogRemote::dirtyAckedRowAbsentFromRemoteIsKeptAndReportedAsDeletionConflict()
{
    OpenedCatalogs catalogs;
    QVERIFY(catalogs.open());

    const QString tripId = QStringLiteral("trpdrt0000000a1");
    const QString expId = QStringLiteral("expdrt0000000e1");
    QVERIFY(isPbRecordId(tripId));
    QVERIFY(isPbRecordId(expId));

    {
        FakeArtworkTransport fake;
        fake.setAutoDeliver(false);
        scriptCreatesAndDays(fake);
        scriptFacts(fake);
        CatalogRemote remote;
        bindCatalogRemote(remote, fake, catalogs);

        TripCatalogEntry trip;
        trip.id = tripId;
        trip.name = QStringLiteral("Initial Trip");
        trip.kind = QStringLiteral("road");
        trip.start = QDate(2026, 7, 10);
        trip.end = QDate(2026, 7, 14);
        catalogs.trips.saveTrip(trip);

        ExpenseEntry exp;
        exp.id = expId;
        exp.tripId = tripId;
        exp.date = QDate(2026, 7, 11);
        exp.amount = 18.0;
        exp.currency = QStringLiteral("EUR");
        exp.note = QStringLiteral("Initial Expense");
        catalogs.expenses.saveExpense(exp);
        drain(fake);

        QVERIFY(catalogs.trips.syncMarks().acked(tripId));
        QVERIFY(catalogs.expenses.syncMarks().acked(expId));
    }

    // Offline edits while the server is gone: acked + dirty.
    TripCatalogEntry editedTrip = catalogs.trips.find(tripId);
    editedTrip.name = QStringLiteral("Edited Trip");
    catalogs.trips.saveTrip(editedTrip);
    ExpenseEntry editedExp = catalogs.expenses.forTrip(tripId).first();
    editedExp.note = QStringLiteral("Edited Expense");
    catalogs.expenses.saveExpense(editedExp);
    QVERIFY(catalogs.trips.syncMarks().acked(tripId));
    QVERIFY(catalogs.trips.syncMarks().dirty(tripId));
    QVERIFY(catalogs.expenses.syncMarks().acked(expId));
    QVERIFY(catalogs.expenses.syncMarks().dirty(expId));

    ContestedSheetModel sheet;
    ContestedSheetModel::install(&sheet);
    struct SheetGuard {
        ~SheetGuard() { ContestedSheetModel::install(nullptr); }
    } guard;

    FakeArtworkTransport fake;
    fake.setAutoDeliver(false);
    fake.script(QStringLiteral("GET"), kTripsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), kSegmentsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), kOccasionsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), kExpensesPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    scriptFacts(fake);

    CatalogRemote remote;
    bindCatalogRemote(remote, fake, catalogs);
    bool refreshed = false;
    remote.refresh([&](bool ok, const QString &err) {
        QVERIFY2(ok, qPrintable(err));
        refreshed = true;
    });
    drain(fake);
    QVERIFY(refreshed);

    QCOMPARE(catalogs.trips.find(tripId).name, QStringLiteral("Edited Trip"));
    QCOMPARE(catalogs.expenses.forTrip(tripId).first().note, QStringLiteral("Edited Expense"));
    QVERIFY(catalogs.trips.syncMarks().dirty(tripId));
    QVERIFY(catalogs.expenses.syncMarks().dirty(expId));
    QVERIFY(sheet.hasContest());
    QVERIFY(sheet.contestedFields().contains(QStringLiteral("__deleted")));
    const QVariantList versions = sheet.versions(QStringLiteral("__deleted"));
    QCOMPARE(versions.size(), 2);
    bool sawLocalFalse = false;
    bool sawRemoteTrue = false;
    for (const QVariant &v : versions) {
        const bool value = v.toMap().value(QStringLiteral("value")).toBool();
        if (!value)
            sawLocalFalse = true;
        else
            sawRemoteTrue = true;
    }
    QVERIFY(sawLocalFalse);
    QVERIFY(sawRemoteTrue);
    QCOMPARE(fake.count(QStringLiteral("PATCH"), kTripsPath + QLatin1Char('/') + tripId), 0);
    QCOMPARE(fake.count(QStringLiteral("PATCH"), kExpensesPath + QLatin1Char('/') + expId), 0);
}

void TstCatalogRemote::pulledTripScopeIsExposedForBookingScopeFallback()
{
    OpenedCatalogs catalogs;
    QVERIFY(catalogs.open());

    const QString tripId = QStringLiteral("trpscp0000000a1");
    QVERIFY(isPbRecordId(tripId));
    QJsonObject sharedTrip = tripRow(tripId, QStringLiteral("Shared Trip"));
    sharedTrip.insert(QStringLiteral("scope"), QStringLiteral(" scp_shared_01 "));

    FakeArtworkTransport fake;
    fake.script(QStringLiteral("GET"), kTripsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{sharedTrip}}}));
    fake.script(QStringLiteral("GET"), kSegmentsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), kOccasionsPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    fake.script(QStringLiteral("GET"), kExpensesPath,
                jsonReply(200, QJsonObject{{QStringLiteral("items"), QJsonArray{}}}));
    scriptFacts(fake);

    CatalogRemote remote;
    bindCatalogRemote(remote, fake, catalogs);
    bool refreshed = false;
    remote.refresh([&](bool ok, const QString &err) {
        QVERIFY2(ok, qPrintable(err));
        refreshed = true;
    });
    QTRY_VERIFY(refreshed);

    QCOMPARE(remote.tripScopeFor(tripId), QStringLiteral("scp_shared_01"));
    QCOMPARE(remote.tripScopeFor(QStringLiteral("trpunknown0000a1")), QString());
}

QTEST_MAIN(TstCatalogRemote)
#include "tst_catalog_remote.moc"
