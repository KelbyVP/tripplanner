#include "CurrencyConverterService.h"
#include "QmlSingleton.h"

#include "PackReader.h"

#include <QJsonObject>

#include <cmath>

// Qt's Q_INIT_RESOURCE declares inside the calling namespace; these callers sit in an anonymous one.
int qInitResources_currencyrates();

namespace {

const QJsonObject &ratePack()
{
    static const QJsonObject pack = [] {
        ::qInitResources_currencyrates();
        const PackRead read = PackReader::shipped(QStringLiteral(
            ":/qt/qml/TripPlanner/kit/data/currency_rates/packs/2026.09.1.json"));
        if (!read.ok())
            return QJsonObject();
        return read.document.object();
    }();
    return pack;
}

QJsonObject quoteFor(const QString &code)
{
    return ratePack().value(QStringLiteral("quotes")).toObject().value(code).toObject();
}

double toUsd(double amount, const QString &code)
{
    const QJsonObject quote = quoteFor(code);
    if (quote.contains(QStringLiteral("usd_per_unit")))
        return amount * quote.value(QStringLiteral("usd_per_unit")).toDouble();
    const double perUsd = quote.value(QStringLiteral("per_usd")).toDouble();
    if (perUsd == 0.0)
        return 0.0;
    return amount / perUsd;
}

double fromUsd(double usd, const QString &code)
{
    const QJsonObject quote = quoteFor(code);
    if (quote.contains(QStringLiteral("usd_per_unit"))) {
        const double perUnit = quote.value(QStringLiteral("usd_per_unit")).toDouble();
        if (perUnit == 0.0)
            return 0.0;
        return usd / perUnit;
    }
    return usd * quote.value(QStringLiteral("per_usd")).toDouble();
}

QJsonObject tipRule(const QString &currency, const QString &category)
{
    return ratePack()
        .value(QStringLiteral("tipping"))
        .toObject()
        .value(currency)
        .toObject()
        .value(category)
        .toObject();
}

} // namespace

CurrencyConverterService::CurrencyConverterService(QObject *parent)
    : QObject(parent)
{
}

CurrencyConverterService *CurrencyConverterService::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<CurrencyConverterService>(engine, [] { return new CurrencyConverterService(nullptr); });
}

double CurrencyConverterService::convert(double amount, const QString &fromCurrency, const QString &toCurrency) const
{
    if (amount <= 0.0)
        return 0.0;
    const QString from = fromCurrency.toUpper();
    const QString to = toCurrency.toUpper();
    if (from == to)
        return amount;
    if (quoteFor(from).isEmpty() || quoteFor(to).isEmpty())
        return 0.0;
    return fromUsd(toUsd(amount, from), to);
}

double CurrencyConverterService::suggestedTip(double amount, const QString &currency, const QString &category) const
{
    if (amount <= 0.0)
        return 0.0;
    const QJsonObject rule = tipRule(currency.toUpper(), category.toLower());
    const QString mode = rule.value(QStringLiteral("mode")).toString();
    if (mode == QLatin1String("round_up")) {
        double rounded = std::ceil(amount);
        if (rounded == amount)
            rounded += 1.0;
        return rounded - amount;
    }
    if (mode == QLatin1String("percent"))
        return amount * rule.value(QStringLiteral("percent")).toDouble();
    return 0.0;
}

QString CurrencyConverterService::etiquetteRule(const QString &currency, const QString &category) const
{
    return tipRule(currency.toUpper(), category.toLower())
        .value(QStringLiteral("etiquette"))
        .toString();
}
