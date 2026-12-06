#include <QtTest>
#include "OccasionFilterService.h"

class TstOccasionFilter : public QObject
{
    Q_OBJECT

private slots:
    void aCategoryNameRoundTripsThroughItsLookup();
    void anUnknownNameLooksUpAsAllAndAnUnlistedCategoryHasNoName();
    void testCategorization();
    void testFilterOccasions();
    void testNextOccasion();
    void testCategoryChoices();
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

    // Dining is the earlier rule, so a tour whose name also says dinner stays dining.
    OccasionRow both;
    both.critical = false;
    both.kind = QStringLiteral("tour");
    both.name = QStringLiteral("Dinner tour");
    QCOMPARE(OccasionFilterService::categorize(both), OccasionCategory::Dining);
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

    // The same minute is not next. The following parsed row is.
    auto atBreakfast = OccasionFilterService::nextOccasion(occasions, QStringLiteral("08:00"));
    QVERIFY(atBreakfast.has_value());
    QCOMPARE(atBreakfast->name, QStringLiteral("Lunch"));

    // A clock that does not parse is not a moment, so nothing is next.
    QVERIFY(!OccasionFilterService::nextOccasion(occasions, QStringLiteral("9:00")).has_value());
    QVERIFY(!OccasionFilterService::nextOccasion(occasions, QString()).has_value());

    // "9:30" does not parse. String order would pick it ("9:30" > "08:00").
    QList<OccasionRow> mixed;
    OccasionRow unpadded;
    unpadded.name = QStringLiteral("Unpadded");
    unpadded.start = QStringLiteral("9:30");
    mixed.append(unpadded);
    OccasionRow ten;
    ten.name = QStringLiteral("Ten");
    ten.start = QStringLiteral("10:00");
    mixed.append(ten);
    auto skipped = OccasionFilterService::nextOccasion(mixed, QStringLiteral("08:00"));
    QVERIFY(skipped.has_value());
    QCOMPARE(skipped->name, QStringLiteral("Ten"));
}

void TstOccasionFilter::testCategoryChoices()
{
    OccasionRow dining;
    dining.critical = false;
    dining.kind = QStringLiteral("dining");
    dining.name = QStringLiteral("Breakfast");

    OccasionRow port;
    port.critical = false;
    port.kind = QStringLiteral("port");
    port.name = QStringLiteral("Arrival");

    QList<OccasionRow> one;
    one.append(dining);
    QStringList diningOnly;
    diningOnly << QStringLiteral("Dining");
    QCOMPARE(OccasionFilterService::categoryChoices(one), diningOnly);

    QList<OccasionRow> two;
    two.append(dining);
    two.append(port);
    QStringList both;
    both << QStringLiteral("All") << QStringLiteral("Dining") << QStringLiteral("Port");
    QCOMPARE(OccasionFilterService::categoryChoices(two), both);

    OccasionRow other;
    other.critical = false;
    other.kind = QStringLiteral("general");
    other.name = QStringLiteral("Pool");
    QList<OccasionRow> plain;
    plain.append(other);
    QStringList allOnly;
    allOnly << QStringLiteral("All");
    QCOMPARE(OccasionFilterService::categoryChoices(plain), allOnly);
}

void TstOccasionFilter::aCategoryNameRoundTripsThroughItsLookup()
{
    for (const OccasionCategory category :
         {OccasionCategory::All, OccasionCategory::Port, OccasionCategory::Excursion,
          OccasionCategory::Dining, OccasionCategory::Entertainment,
          OccasionCategory::Deadline}) {
        const QString name = OccasionFilterService::categoryName(category);
        QVERIFY(!name.isEmpty());
        QVERIFY(OccasionFilterService::categoryByName(name) == category);
    }
    QCOMPARE(OccasionFilterService::categoryName(OccasionCategory::Dining),
             QStringLiteral("Dining"));
    QVERIFY(OccasionFilterService::categoryByName(QStringLiteral("Excursion"))
            == OccasionCategory::Excursion);
}

void TstOccasionFilter::anUnknownNameLooksUpAsAllAndAnUnlistedCategoryHasNoName()
{
    QVERIFY(OccasionFilterService::categoryByName(QStringLiteral("Karaoke"))
            == OccasionCategory::All);
    QVERIFY(OccasionFilterService::categoryByName(QString()) == OccasionCategory::All);
    QVERIFY(OccasionFilterService::categoryName(static_cast<OccasionCategory>(99)).isEmpty());
}

QTEST_APPLESS_MAIN(TstOccasionFilter)
#include "tst_occasion_filter.moc"
