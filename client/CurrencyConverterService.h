#pragma once

#include <QJsonObject>
#include <QObject>
#include <QQmlEngine>
#include <QString>

class CurrencyConverterService : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(CurrencyConverter)
    QML_SINGLETON

public:
    explicit CurrencyConverterService(QObject *parent);

    static CurrencyConverterService *instance();
    static CurrencyConverterService *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    Q_INVOKABLE double convert(double amount, const QString &fromCurrency, const QString &toCurrency) const;
    Q_INVOKABLE double suggestedTip(double amount, const QString &currency, const QString &category) const;
    Q_INVOKABLE QString etiquetteRule(const QString &currency, const QString &category) const;

    void applyLiveQuotes(const QJsonObject &quotes);
    void clearLiveQuotes();
    bool hasLiveQuotes() const;

signals:
    void ratesChanged();
};
