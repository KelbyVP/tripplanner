#include "CurrencyConverterService.h"
#include <cmath>

CurrencyConverterService::CurrencyConverterService(QObject *parent)
    : QObject(parent)
{
}

CurrencyConverterService *CurrencyConverterService::create(QQmlEngine *, QJSEngine *)
{
    static CurrencyConverterService *instance = nullptr;
    if (!instance) {
        instance = new CurrencyConverterService();
    }
    QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
    return instance;
}

double CurrencyConverterService::convert(double amount, const QString &fromCurrency, const QString &toCurrency) const
{
    if (amount <= 0.0) return 0.0;
    
    QString from = fromCurrency.toUpper();
    QString to = toCurrency.toUpper();
    
    if (from == to) return amount;
    
    double amountInUsd = amount;
    if (from == "EUR") amountInUsd = amount * 1.10;
    else if (from == "GBP") amountInUsd = amount * 1.25;
    else if (from == "CAD") amountInUsd = amount / 1.35;
    else if (from != "USD") return 0.0;
    
    if (to == "USD") return amountInUsd;
    else if (to == "EUR") return amountInUsd / 1.10;
    else if (to == "GBP") return amountInUsd / 1.25;
    else if (to == "CAD") return amountInUsd * 1.35;
    
    return 0.0;
}

double CurrencyConverterService::suggestedTip(double amount, const QString &currency, const QString &category) const
{
    if (amount <= 0.0) return 0.0;

    QString curr = currency.toUpper();
    QString cat = category.toLower();

    if (curr == "EUR" || curr == "GBP") {
        if (cat == "taxi") {
            double rounded = std::ceil(amount);
            if (rounded == amount) {
                rounded += 1.0;
            }
            return rounded - amount;
        } else if (cat == "dining") {
            return amount * 0.10; // 10%
        }
    } else if (curr == "USD") {
        if (cat == "dining") {
            return amount * 0.18; // 18%
        } else if (cat == "taxi") {
            return amount * 0.15; // 15%
        }
    }
    
    return 0.0;
}

QString CurrencyConverterService::etiquetteRule(const QString &currency, const QString &category) const
{
    QString curr = currency.toUpper();
    QString cat = category.toLower();

    if (curr == "EUR" || curr == "GBP") {
        if (cat == "taxi")
            return QStringLiteral("Round up to the next euro/pound");
        if (cat == "dining")
            return QStringLiteral("5-10% for good table service; discretionary");
    } else if (curr == "USD") {
        if (cat == "taxi")
            return QStringLiteral("15-20% standard");
        if (cat == "dining")
            return QStringLiteral("18-20% standard");
    }

    return QString();
}

