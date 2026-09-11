#include <QtTest>
#include "OccasionFilterService.h"

class TstOccasionFilter : public QObject
{
    Q_OBJECT

private slots:
    void testCategorization();
    void testFilterOccasions();
    void testNextOccasion();
};

void TstOccasionFilter::testCategorization()
{
    OccasionRow deadlineOcc;
    deadlineOcc.critical = true;
    deadlineOcc.name = QStringLiteral("All Aboard");
    QCOMPARE(OccasionFilterService::categorize(deadlineOcc), OccasionCategory::Deadline);

    OccasionRow diningOcc;
    diningOcc.critical = false;
    diningOcc.kind = QStringLiteral("dining");
    diningOcc.name = QStringLiteral("Cagney's Steakhouse Dinner");
    QCOMPARE(OccasionFilterService::categorize(diningOcc), OccasionCategory::Dining);

    OccasionRow excursionOcc;
    excursionOcc.critical = false;
    excursionOcc.kind = QStringLiteral("tour");
    excursionOcc.name = QStringLiteral("Rock of Gibraltar Tour");
    QCOMPARE(OccasionFilterService::categorize(excursionOcc), OccasionCategory::Excursion);

    OccasionRow entertainmentOcc;
    entertainmentOcc.critical = false;
    entertainmentOcc.kind = QStringLiteral("show");
    entertainmentOcc.name = QStringLiteral("Broadway Review");
    QCOMPARE(OccasionFilterService::categorize(entertainmentOcc), OccasionCategory::Entertainment);

    OccasionRow portOcc;
    portOcc.critical = false;
    portOcc.kind = QStringLiteral("port");
    portOcc.name = QStringLiteral("Arrival in Halifax");
    QCOMPARE(OccasionFilterService::categorize(portOcc), OccasionCategory::Port);

    OccasionRow otherOcc;
    otherOcc.critical = false;
    otherOcc.kind = QStringLiteral("general");
    otherOcc.name = QStringLiteral("Pool Deck Relaxation");
    QCOMPARE(OccasionFilterService::categorize(otherOcc), OccasionCategory::All);
}

void TstOccasionFilter::testFilterOccasions()
{
    QList<OccasionRow> occasions;

    OccasionRow d1;
    d1.critical = false;
    d1.kind = QStringLiteral("dining");
    d1.name = QStringLiteral("Breakfast");
    d1.start = QStringLiteral("08:00");
    occasions.append(d1);

    OccasionRow e1;
    e1.critical = false;
    e1.kind = QStringLiteral("tour");
    e1.name = QStringLiteral("Walking Tour");
    e1.start = QStringLiteral("10:00");
    occasions.append(e1);

    OccasionRow d2;
    d2.critical = false;
    d2.kind = QStringLiteral("dinner");
    d2.name = QStringLiteral("Dinner at Manhattan Room");
    d2.start = QStringLiteral("18:30");
    occasions.append(d2);

    QCOMPARE(OccasionFilterService::filterOccasions(occasions, OccasionCategory::All).size(), 3);
    QCOMPARE(OccasionFilterService::filterOccasions(occasions, OccasionCategory::Dining).size(), 2);
    QCOMPARE(OccasionFilterService::filterOccasions(occasions, OccasionCategory::Excursion).size(), 1);
    QCOMPARE(OccasionFilterService::filterOccasions(occasions, OccasionCategory::Entertainment).size(), 0);
}

void TstOccasionFilter::testNextOccasion()
{
    QList<OccasionRow> occasions;

    OccasionRow o1;
    o1.name = QStringLiteral("Breakfast");
    o1.start = QStringLiteral("08:00");
    occasions.append(o1);

    OccasionRow o2;
    o2.name = QStringLiteral("Lunch");
    o2.start = QStringLiteral("12:30");
    occasions.append(o2);

    OccasionRow o3;
    o3.name = QStringLiteral("Dinner");
    o3.start = QStringLiteral("19:00");
    occasions.append(o3);

    auto next1 = OccasionFilterService::nextOccasion(occasions, QStringLiteral("07:30"));
    QVERIFY(next1.has_value());
    QCOMPARE(next1->name, QStringLiteral("Breakfast"));

    auto next2 = OccasionFilterService::nextOccasion(occasions, QStringLiteral("09:00"));
    QVERIFY(next2.has_value());
    QCOMPARE(next2->name, QStringLiteral("Lunch"));

    auto next3 = OccasionFilterService::nextOccasion(occasions, QStringLiteral("20:00"));
    QVERIFY(!next3.has_value());
}

QTEST_APPLESS_MAIN(TstOccasionFilter)
#include "tst_occasion_filter.moc"
