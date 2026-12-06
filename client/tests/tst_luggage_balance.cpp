#include <QtTest>
#include "prepare/LuggageBalanceCalculator.h"

using namespace TripPlanner;

class tst_luggage_balance : public QObject {
    Q_OBJECT

private slots:
    void testAddingItems()
    {
        LuggageBalanceCalculator calc(nullptr);
        calc.addBag("bag1", "Carry-on", 10.0, 2.0); // 10kg limit, 2kg tare
        
        calc.addItemWeight("bag1", 1.5, 2); // 3.0 kg
        calc.addItemWeight("bag1", 0.5, 1); // 0.5 kg
        
        // Total should be 2.0 (tare) + 3.0 + 0.5 = 5.5 kg
        QCOMPARE(calc.totalWeightKg("bag1"), 5.5);
    }

    void testOverweight()
    {
        LuggageBalanceCalculator calc(nullptr);
        calc.addBag("bag2", "Checked", 23.0, 4.0);
        
        QVERIFY(!calc.isOverweight("bag2"));
        
        calc.addItemWeight("bag2", 10.0, 2); // 20.0 kg contents
        // Total is 24.0 kg, which is > 23.0
        
        QVERIFY(calc.isOverweight("bag2"));
        QCOMPARE(calc.totalWeightKg("bag2"), 24.0);
    }

    void testRemainingAllowance()
    {
        LuggageBalanceCalculator calc(nullptr);
        calc.addBag("bag3", "Personal", 5.0, 1.0);
        
        // 5.0 - 1.0 = 4.0
        QCOMPARE(calc.remainingAllowanceKg("bag3"), 4.0);
        
        calc.addItemWeight("bag3", 2.0, 1); // +2.0
        QCOMPARE(calc.remainingAllowanceKg("bag3"), 2.0);
        
        calc.addItemWeight("bag3", 5.0, 1); // +5.0 => total 8.0, remaining 0
        QCOMPARE(calc.remainingAllowanceKg("bag3"), 0.0);
    }

    void testConversions()
    {
        // 1 kg = 2.20462 lbs
        double kg = 10.0;
        double lbs = LuggageBalanceCalculator::kgToLbs(kg);
        QVERIFY(qAbs(lbs - 22.0462) < 0.001);
        
        double backToKg = LuggageBalanceCalculator::lbsToKg(lbs);
        QVERIFY(qAbs(backToKg - 10.0) < 0.001);
    }

    void testNonexistentBag()
    {
        LuggageBalanceCalculator calc(nullptr);
        calc.addItemWeight("missing", 5.0, 1);
        QCOMPARE(calc.totalWeightKg("missing"), 0.0);
        QVERIFY(!calc.isOverweight("missing"));
        QCOMPARE(calc.remainingAllowanceKg("missing"), 0.0);
    }

    void testBagLabel()
    {
        // Brief 22 K5. The QML bar row paints the label the bag was built
        // with; QML never invents a bag name.
        LuggageBalanceCalculator calc(nullptr);
        QCOMPARE(calc.bagLabel("checked"), QStringLiteral("Checked Bag"));
        QCOMPARE(calc.bagLabel("carryon"), QStringLiteral("Carry-on"));
        QCOMPARE(calc.bagLabel("missing"), QString());
    }

    void testDefaultBagsAndProperties()
    {
        LuggageBalanceCalculator calc(nullptr);
        // Default initialized: checked (23kg limit, 3.5kg tare) & carryon (10kg limit, 2.0kg tare)
        QCOMPARE(calc.checkedLimit(), 23.0);
        QCOMPARE(calc.carryOnLimit(), 10.0);
        QCOMPARE(calc.checkedWeight(), 3.5);
        QCOMPARE(calc.carryOnWeight(), 2.0);
        QVERIFY(!calc.isCheckedOver());
        QVERIFY(!calc.isCarryOnOver());
        QCOMPARE(calc.checkedRemaining(), 19.5);
        QCOMPARE(calc.carryOnRemaining(), 8.0);

        calc.addItemWeight("checked", 20.0, 1);
        QCOMPARE(calc.checkedWeight(), 23.5);
        QVERIFY(calc.isCheckedOver());
        QCOMPARE(calc.checkedRemaining(), 0.0);
    }

    void testCreateSingleton()
    {
        LuggageBalanceCalculator *a = LuggageBalanceCalculator::create(nullptr, nullptr);
        LuggageBalanceCalculator *b = LuggageBalanceCalculator::create(nullptr, nullptr);
        QVERIFY(a);
        QCOMPARE(a, b);
        QCOMPARE(a->checkedLimit(), 23.0);
        QCOMPARE(a->carryOnLimit(), 10.0);
    }
};

QTEST_MAIN(tst_luggage_balance)
#include "tst_luggage_balance.moc"
