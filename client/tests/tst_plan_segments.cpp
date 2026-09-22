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

QTEST_MAIN(TstPlanSegments)
#include "tst_plan_segments.moc"
