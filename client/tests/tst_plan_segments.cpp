// TP-14. Plan tiles write segments; cruise is sail.
#include "TpNoModalDialogs.h"

#include <QtTest>
#include <QTemporaryDir>

#include "PlanViewModel.h"
#include "SegmentCatalogStore.h"

class TstPlanSegments : public QObject
{
    Q_OBJECT

private slots:
    void cruiseWritesSailSegmentOnce();
    void flightStayDriveKinds();
    void noTripRefusesWrites();
    void storePersistenceAndRemoval();
    void forTripFiltersOtherTrips();
    void jsonRoundTripKeepsOperator();
    void saveSegmentRejectsInvalid();
    void setStoragePathReloads();
    void updatingASegmentAndAMissDoNotRewrite();
};

void TstPlanSegments::cruiseWritesSailSegmentOnce()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SegmentCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("segments.json")));
    store.clear();

    PlanViewModel plan(&store);
    plan.setActiveTrip(QStringLiteral("escape-2026"), QStringLiteral("Escape"),
                       QStringLiteral("cruise"), QStringLiteral("2026-09-26"),
                       QStringLiteral("2026-10-12"));
    QCOMPARE(plan.tripName(), QStringLiteral("Escape"));
    QCOMPARE(plan.tripKindLabel(), QStringLiteral("Cruise"));
    QVERIFY(plan.tripDateSpan().contains(QStringLiteral("2026")));

    const QString id1 = plan.addCruise(QStringLiteral("NCL"));
    QVERIFY(!id1.isEmpty());
    QVERIFY(plan.hasSailSegment());
    QCOMPARE(plan.segmentCount(), 1);
    QCOMPARE(store.forTrip(QStringLiteral("escape-2026")).first().kind, QStringLiteral("sail"));

    const QString id2 = plan.addCruise();
    QCOMPARE(id2, id1);
    QCOMPARE(plan.segmentCount(), 1);
}

void TstPlanSegments::flightStayDriveKinds()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SegmentCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("segments.json")));
    store.clear();

    PlanViewModel plan(&store);
    plan.setActiveTrip(QStringLiteral("t1"), QStringLiteral("Trip"), QStringLiteral("general"),
                       QString(), QString());

    QVERIFY(!plan.addFlightSegment().isEmpty());
    QVERIFY(!plan.addStaySegment().isEmpty());
    QVERIFY(!plan.addDriveSegment().isEmpty());
    QCOMPARE(plan.segmentCount(), 3);
    QVERIFY(PlanViewModel::isKnownSegmentKind(QStringLiteral("sail")));
    QVERIFY(!PlanViewModel::isKnownSegmentKind(QStringLiteral("rail")));
}

void TstPlanSegments::noTripRefusesWrites()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SegmentCatalogStore store;
    store.setStoragePath(dir.filePath(QStringLiteral("segments.json")));
    store.clear();

    PlanViewModel plan(&store);
    QCOMPARE(plan.addCruise(), QString());
    QCOMPARE(plan.segmentCount(), 0);
}

void TstPlanSegments::storePersistenceAndRemoval()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("segments.json"));

    SegmentCatalogStore writer;
    writer.setStoragePath(path);
    writer.clear();

    SegmentCatalogEntry seg;
    seg.id = QStringLiteral("seg-1");
    seg.tripId = QStringLiteral("escape-2026");
    seg.kind = QStringLiteral("flight");
    seg.operatorName = QStringLiteral("Delta");
    seg.start = QDate(2026, 9, 23);
    seg.end = QDate(2026, 9, 23);
    writer.saveSegment(seg);

    SegmentCatalogStore reader;
    reader.setStoragePath(path);
    QCOMPARE(reader.segments().size(), 1);
    QCOMPARE(reader.segments().first().operatorName, QStringLiteral("Delta"));

    writer.removeSegment(QStringLiteral("seg-1"));
    SegmentCatalogStore reread;
    reread.setStoragePath(path);
    QCOMPARE(reread.segments().size(), 0);
}

void TstPlanSegments::forTripFiltersOtherTrips()
{
    SegmentCatalogStore store;
    store.clear();

    SegmentCatalogEntry a;
    a.id = QStringLiteral("a");
    a.tripId = QStringLiteral("trip-a");
    a.kind = QStringLiteral("stay");
    store.saveSegment(a);

    SegmentCatalogEntry b;
    b.id = QStringLiteral("b");
    b.tripId = QStringLiteral("trip-b");
    b.kind = QStringLiteral("drive");
    store.saveSegment(b);

    QCOMPARE(store.forTrip(QStringLiteral("trip-a")).size(), 1);
    QCOMPARE(store.forTrip(QStringLiteral("trip-a")).first().kind, QStringLiteral("stay"));
}

void TstPlanSegments::jsonRoundTripKeepsOperator()
{
    SegmentCatalogEntry original;
    original.id = QStringLiteral("json-seg");
    original.tripId = QStringLiteral("t1");
    original.kind = QStringLiteral("sail");
    original.operatorName = QStringLiteral("NCL");
    original.start = QDate(2026, 9, 26);
    original.end = QDate(2026, 10, 12);

    const SegmentCatalogEntry parsed = SegmentCatalogEntry::fromJson(original.toJson());
    QCOMPARE(parsed.operatorName, QStringLiteral("NCL"));
    QCOMPARE(parsed.start, original.start);
    QCOMPARE(parsed.end, original.end);
}

void TstPlanSegments::saveSegmentRejectsInvalid()
{
    SegmentCatalogStore store;
    store.clear();
    const int before = store.segments().size();

    SegmentCatalogEntry missingKind;
    missingKind.id = QStringLiteral("x");
    missingKind.tripId = QStringLiteral("t1");
    store.saveSegment(missingKind);
    QCOMPARE(store.segments().size(), before);

    SegmentCatalogEntry missingTrip;
    missingTrip.id = QStringLiteral("y");
    missingTrip.kind = QStringLiteral("flight");
    store.saveSegment(missingTrip);
    QCOMPARE(store.segments().size(), before);
}

void TstPlanSegments::setStoragePathReloads()
{
    QTemporaryDir dirA;
    QTemporaryDir dirB;
    QVERIFY(dirA.isValid() && dirB.isValid());

    SegmentCatalogStore writer;
    writer.setStoragePath(dirA.filePath(QStringLiteral("segments.json")));
    writer.clear();

    SegmentCatalogEntry seg;
    seg.id = QStringLiteral("reload-seg");
    seg.tripId = QStringLiteral("trip-a");
    seg.kind = QStringLiteral("stay");
    writer.saveSegment(seg);

    SegmentCatalogStore reader;
    reader.setStoragePath(dirA.filePath(QStringLiteral("segments.json")));
    QCOMPARE(reader.segments().size(), 1);

    reader.setStoragePath(dirB.filePath(QStringLiteral("segments.json")));
    QCOMPARE(reader.segments().size(), 0);

    reader.setStoragePath(dirA.filePath(QStringLiteral("segments.json")));
    QCOMPARE(reader.segments().size(), 1);
}

void TstPlanSegments::updatingASegmentAndAMissDoNotRewrite()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("segments.json"));

    SegmentCatalogStore store;
    store.setStoragePath(path);
    store.setStoragePath(path);
    store.clear();

    SegmentCatalogEntry seg;
    seg.id = QStringLiteral("seg-1");
    seg.tripId = QStringLiteral("escape-2026");
    seg.kind = QStringLiteral("flight");
    seg.operatorName = QStringLiteral("Delta");
    store.saveSegment(seg);

    seg.operatorName = QStringLiteral("United");
    store.saveSegment(seg);
    QCOMPARE(store.segments().size(), 1);
    QCOMPARE(store.segments().first().operatorName, QStringLiteral("United"));

    store.removeSegment(QStringLiteral("missing"));
    QCOMPARE(store.segments().size(), 1);
}

QTEST_MAIN(TstPlanSegments)
#include "tst_plan_segments.moc"
