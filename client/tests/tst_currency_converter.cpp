#include <QtTest>
#include "CurrencyConverterService.h"
#include <cmath>

class tst_CurrencyConverter : public QObject
{
    Q_OBJECT

private slots:
    void testConversions();
    void testTipSuggestions();
    void testEdgeCases();
};

void tst_CurrencyConverter::testConversions()
{
    CurrencyConverterService svc;
    
    // USD -> EUR
    QCOMPARE_LE(std::abs(svc.convert(110.0, "USD", "EUR") - 100.0), 0.01);
    
    // EUR -> USD
    QCOMPARE_LE(std::abs(svc.convert(100.0, "EUR", "USD") - 110.0), 0.01);
    
    // USD -> GBP
    QCOMPARE_LE(std::abs(svc.convert(125.0, "USD", "GBP") - 100.0), 0.01);
    
    // GBP -> USD
    QCOMPARE_LE(std::abs(svc.convert(100.0, "GBP", "USD") - 125.0), 0.01);
    
    // GBP -> EUR
    QCOMPARE_LE(std::abs(svc.convert(100.0, "GBP", "EUR") - 113.636), 0.01);
    
    // Same currency
    QCOMPARE(svc.convert(50.0, "USD", "USD"), 50.0);
}

void tst_CurrencyConverter::testTipSuggestions()
{
    CurrencyConverterService svc;
    
    // EUR Taxi
    QCOMPARE_LE(std::abs(svc.suggestedTip(10.5, "EUR", "taxi") - 0.5), 0.01);
    QCOMPARE_LE(std::abs(svc.suggestedTip(11.0, "EUR", "taxi") - 1.0), 0.01);
    
    // EUR Dining
    QCOMPARE_LE(std::abs(svc.suggestedTip(50.0, "EUR", "dining") - 5.0), 0.01);
    
    // GBP Taxi
    QCOMPARE_LE(std::abs(svc.suggestedTip(10.5, "GBP", "taxi") - 0.5), 0.01);
    
    // GBP Dining
    QCOMPARE_LE(std::abs(svc.suggestedTip(50.0, "GBP", "dining") - 5.0), 0.01);
    
    // USD Taxi
    QCOMPARE_LE(std::abs(svc.suggestedTip(100.0, "USD", "taxi") - 15.0), 0.01);
    
    // USD Dining
    QCOMPARE_LE(std::abs(svc.suggestedTip(100.0, "USD", "dining") - 18.0), 0.01);
}

void tst_CurrencyConverter::testEdgeCases()
{
    CurrencyConverterService svc;
    
    // Negative or zero amounts
    QCOMPARE(svc.convert(0.0, "USD", "EUR"), 0.0);
    QCOMPARE(svc.convert(-50.0, "USD", "EUR"), 0.0);
    
    QCOMPARE(svc.suggestedTip(0.0, "USD", "dining"), 0.0);
    QCOMPARE(svc.suggestedTip(-10.0, "EUR", "taxi"), 0.0);
    
    // Unknown currency
    QCOMPARE(svc.convert(100.0, "XXX", "USD"), 0.0);
    QCOMPARE(svc.convert(100.0, "USD", "XXX"), 0.0);
    QCOMPARE(svc.suggestedTip(100.0, "XXX", "dining"), 0.0);
    
    // Unknown category
    QCOMPARE(svc.suggestedTip(100.0, "USD", "something"), 0.0);
    QCOMPARE(svc.suggestedTip(100.0, "EUR", "something"), 0.0);
    QCOMPARE(svc.suggestedTip(100.0, "GBP", "something"), 0.0);

    // Parent constructor
    CurrencyConverterService svcWithParent(this);
    QCOMPARE(svcWithParent.convert(10.0, "USD", "USD"), 10.0);
}

QTEST_MAIN(tst_CurrencyConverter)
#include "tst_currency_converter.moc"
