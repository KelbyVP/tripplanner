#include "MoneyRates.h"

#include "CurrencyConverterService.h"

#include <cmath>

namespace MoneyRates {

namespace {

double fallbackPerUsd(const QString &code)
{
    if (code == QLatin1String("CHF"))
        return 0.88;
    if (code == QLatin1String("AUD"))
        return 1.52;
    if (code == QLatin1String("JPY"))
        return 148.0;
    if (code == QLatin1String("MXN"))
        return 19.50;
    return 0.0;
}

double roundUpIncrement(double bill)
{
    double rounded = std::ceil(bill);
    if (rounded == bill)
        rounded += 1.0;
    return rounded - bill;
}

} // namespace

QStringList supportedCurrencies()
{
    return {
        QStringLiteral("USD"),
        QStringLiteral("EUR"),
        QStringLiteral("GBP"),
        QStringLiteral("CAD"),
        QStringLiteral("CHF"),
        QStringLiteral("AUD"),
        QStringLiteral("JPY"),
        QStringLiteral("MXN"),
    };
}

QStringList expenseCategories()
{
    return {
        QStringLiteral("dining"),
        QStringLiteral("shore"),
        QStringLiteral("transit"),
        QStringLiteral("onboard"),
        QStringLiteral("hotel"),
        QStringLiteral("other"),
    };
}

QStringList defaultTravelers()
{
    return {
        QStringLiteral("Kelby"),
        QStringLiteral("Jill"),
        QStringLiteral("Clint"),
        QStringLiteral("Dawnell"),
    };
}

QStringList splitRuleChoices()
{
    return {
        QStringLiteral("even"),
        QStringLiteral("couple"),
        QStringLiteral("solo"),
    };
}

QString formatFixed(double value)
{
    return QString::number(value, 'f', 2);
}

double convertToUsd(double amount, const QString &fromCurrency)
{
    if (amount <= 0.0)
        return 0.0;
    const QString from = fromCurrency.trimmed().toUpper();
    if (from.isEmpty())
        return 0.0;
    if (from == QLatin1String("USD"))
        return amount;

    CurrencyConverterService *svc = CurrencyConverterService::instance();
    const double viaService = svc->convert(amount, from, QStringLiteral("USD"));
    if (viaService > 0.0)
        return viaService;

    const double perUsd = fallbackPerUsd(from);
    return perUsd > 0.0 ? (amount / perUsd) : 0.0;
}

double convertFromUsd(double usdAmount, const QString &toCurrency)
{
    if (usdAmount <= 0.0)
        return 0.0;
    const QString to = toCurrency.trimmed().toUpper();
    if (to.isEmpty())
        return 0.0;
    if (to == QLatin1String("USD"))
        return usdAmount;

    CurrencyConverterService *svc = CurrencyConverterService::instance();
    const double viaService = svc->convert(usdAmount, QStringLiteral("USD"), to);
    if (viaService > 0.0)
        return viaService;

    const double perUsd = fallbackPerUsd(to);
    return perUsd > 0.0 ? (usdAmount * perUsd) : 0.0;
}

double convert(double amount, const QString &fromCurrency, const QString &toCurrency)
{
    if (amount <= 0.0)
        return 0.0;
    const QString from = fromCurrency.trimmed().toUpper();
    const QString to = toCurrency.trimmed().toUpper();
    if (from.isEmpty() || to.isEmpty())
        return 0.0;
    if (from == to)
        return amount;

    CurrencyConverterService *svc = CurrencyConverterService::instance();
    const double direct = svc->convert(amount, from, to);
    if (direct > 0.0)
        return direct;

    const double usd = convertToUsd(amount, from);
    return usd > 0.0 ? convertFromUsd(usd, to) : 0.0;
}

double suggestedTip(double bill, const QString &currency, const QString &category)
{
    if (bill <= 0.0)
        return 0.0;
    const QString curr = currency.trimmed().toUpper();
    const QString cat = category.trimmed().toLower();
    CurrencyConverterService *svc = CurrencyConverterService::instance();
    if (!svc->etiquetteRule(curr, cat).isEmpty())
        return svc->suggestedTip(bill, curr, cat);

    if (curr == QLatin1String("JPY"))
        return 0.0;
    if (curr == QLatin1String("CAD"))
        return (cat == QLatin1String("taxi") || cat == QLatin1String("dining")) ? (bill * 0.15) : 0.0;
    if (curr == QLatin1String("MXN")) {
        if (cat == QLatin1String("taxi"))
            return bill * 0.10;
        if (cat == QLatin1String("dining"))
            return bill * 0.12;
        return 0.0;
    }
    if (curr == QLatin1String("CHF")) {
        if (cat == QLatin1String("taxi"))
            return roundUpIncrement(bill);
        if (cat == QLatin1String("dining"))
            return bill * 0.05;
        return 0.0;
    }
    if (curr == QLatin1String("AUD")) {
        if (cat == QLatin1String("taxi"))
            return roundUpIncrement(bill);
        if (cat == QLatin1String("dining"))
            return bill * 0.10;
        return 0.0;
    }
    return 0.0;
}

QString tipEtiquette(const QString &currency, const QString &category)
{
    const QString curr = currency.trimmed().toUpper();
    const QString cat = category.trimmed().toLower();
    const QString shipped = CurrencyConverterService::instance()->etiquetteRule(curr, cat);
    if (!shipped.isEmpty())
        return shipped;

    if (curr == QLatin1String("JPY"))
        return QStringLiteral("Tipping is not customary in Japan");
    if (curr == QLatin1String("CAD")) {
        if (cat == QLatin1String("taxi"))
            return QStringLiteral("15% standard");
        if (cat == QLatin1String("dining"))
            return QStringLiteral("15-18% standard");
    }
    if (curr == QLatin1String("MXN")) {
        if (cat == QLatin1String("taxi"))
            return QStringLiteral("10% optional for luggage help");
        if (cat == QLatin1String("dining"))
            return QStringLiteral("10-15% customary");
    }
    if (curr == QLatin1String("CHF")) {
        if (cat == QLatin1String("taxi"))
            return QStringLiteral("Service included; round up");
        if (cat == QLatin1String("dining"))
            return QStringLiteral("Service included; 5% for great service");
    }
    if (curr == QLatin1String("AUD")) {
        if (cat == QLatin1String("taxi"))
            return QStringLiteral("Round up fare; discretionary");
        if (cat == QLatin1String("dining"))
            return QStringLiteral("Optional 10% for table service");
    }
    return QString();
}

} // namespace MoneyRates
