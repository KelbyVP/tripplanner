#include <QtTest>
#include "CurrencyConverterService.h"
#include <cmath>

class tst_CurrencyConverter : public QObject
{
    Q_OBJECT

private slots:
    void testConversions();
    void testCadConversions();
    void testTipSuggestions();
    void testEtiquetteRules();
    void testEdgeCases();
    void testSingletonCreate();
    void testLiveQuotesOverrideAndFallback();
};

void tst_CurrencyConverter::testConversions()
{
    CurrencyConverterService svc(nullptr);
    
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

void tst_CurrencyConverter::testCadConversions()
{
    CurrencyConverterService svc(nullptr);

    // USD -> CAD (1 USD = 1.35 CAD)
    QCOMPARE_LE(std::abs(svc.convert(100.0, "USD", "CAD") - 135.0), 0.01);

    // CAD -> USD (135 CAD = 100 USD)
    QCOMPARE_LE(std::abs(svc.convert(135.0, "CAD", "USD") - 100.0), 0.01);

    // EUR -> CAD (100 EUR = 110 USD = 148.5 CAD)
    QCOMPARE_LE(std::abs(svc.convert(100.0, "EUR", "CAD") - 148.5), 0.01);

    // CAD -> EUR (148.5 CAD = 110 USD = 100 EUR)
    QCOMPARE_LE(std::abs(svc.convert(148.5, "CAD", "EUR") - 100.0), 0.01);
}

void tst_CurrencyConverter::testTipSuggestions()
{
    CurrencyConverterService svc(nullptr);
    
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

void tst_CurrencyConverter::testEtiquetteRules()
{
    CurrencyConverterService svc(nullptr);

    QCOMPARE(svc.etiquetteRule("EUR", "taxi"), QStringLiteral("Round up to the next euro/pound"));
    QCOMPARE(svc.etiquetteRule("GBP", "taxi"), QStringLiteral("Round up to the next euro/pound"));
    QCOMPARE(svc.etiquetteRule("EUR", "dining"), QStringLiteral("5-10% for good table service; discretionary"));
    QCOMPARE(svc.etiquetteRule("GBP", "dining"), QStringLiteral("5-10% for good table service; discretionary"));
    QCOMPARE(svc.etiquetteRule("USD", "taxi"), QStringLiteral("15-20% standard"));
    QCOMPARE(svc.etiquetteRule("USD", "dining"), QStringLiteral("18-20% standard"));

    // Fallbacks
    QVERIFY(svc.etiquetteRule("CAD", "taxi").isEmpty());
    QVERIFY(svc.etiquetteRule("EUR", "other").isEmpty());
    QVERIFY(svc.etiquetteRule("USD", "other").isEmpty());
}

void tst_CurrencyConverter::testEdgeCases()
{
    CurrencyConverterService svc(nullptr);
    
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

void tst_CurrencyConverter::testSingletonCreate()
{
    CurrencyConverterService *svc = CurrencyConverterService::create(nullptr, nullptr);
    QVERIFY(svc != nullptr);
    QCOMPARE_LE(std::abs(svc->convert(100.0, "USD", "CAD") - 135.0), 0.01);
}

void tst_CurrencyConverter::testLiveQuotesOverrideAndFallback()
{
    CurrencyConverterService svc(nullptr);
    svc.clearLiveQuotes();
    QVERIFY(!svc.hasLiveQuotes());

    QSignalSpy spy(CurrencyConverterService::instance(), &CurrencyConverterService::ratesChanged);
    QJsonObject live;
    live.insert(QStringLiteral("EUR"), QJsonObject{{QStringLiteral("per_usd"), 1.00}});
    live.insert(QStringLiteral("CAD"), 1.40);
    svc.applyLiveQuotes(live);

    QVERIFY(svc.hasLiveQuotes());
    QVERIFY(spy.count() >= 1);
    QCOMPARE_LE(std::abs(svc.convert(100.0, "USD", "EUR") - 100.0), 0.01);
    QCOMPARE_LE(std::abs(svc.convert(100.0, "USD", "CAD") - 140.0), 0.01);
    // GBP was omitted from live quotes and must fall back to shipped 2026.09.1 pack
    QCOMPARE_LE(std::abs(svc.convert(125.0, "USD", "GBP") - 100.0), 0.01);

    svc.clearLiveQuotes();
    QVERIFY(!svc.hasLiveQuotes());
    QCOMPARE_LE(std::abs(svc.convert(110.0, "USD", "EUR") - 100.0), 0.01);
}

QTEST_MAIN(tst_CurrencyConverter)
#include "tst_currency_converter.moc"
