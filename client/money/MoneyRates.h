#pragma once

#include <QString>
#include <QStringList>

namespace MoneyRates {

QStringList supportedCurrencies();
QStringList expenseCategories();
QStringList defaultTravelers();
QStringList splitRuleChoices();

QString formatFixed(double value);
double convertToUsd(double amount, const QString &fromCurrency);
double convertFromUsd(double usdAmount, const QString &toCurrency);
double convert(double amount, const QString &fromCurrency, const QString &toCurrency);

double suggestedTip(double bill, const QString &currency, const QString &category);
QString tipEtiquette(const QString &currency, const QString &category);

} // namespace MoneyRates
