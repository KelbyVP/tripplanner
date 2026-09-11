#pragma once

#include <QString>
#include <QObject>

class CurrencyConverterService : public QObject
{
    Q_OBJECT
public:
    explicit CurrencyConverterService(QObject *parent = nullptr);

    Q_INVOKABLE double convert(double amount, const QString &fromCurrency, const QString &toCurrency) const;
    Q_INVOKABLE double suggestedTip(double amount, const QString &currency, const QString &category) const;
};
