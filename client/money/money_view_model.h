#pragma once

#include "ITripRepository.h"

#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QVariantList>

class MoneyViewModel : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(Money)
    QML_SINGLETON

    Q_PROPERTY(int totalGbp READ totalGbp NOTIFY totalsChanged)
    Q_PROPERTY(int totalEur READ totalEur NOTIFY totalsChanged)
    Q_PROPERTY(bool hasForeignCashNeeds READ hasForeignCashNeeds NOTIFY totalsChanged)
    Q_PROPERTY(QVariantList currencyPlans READ currencyPlans NOTIFY plansChanged)
    Q_PROPERTY(QString emptyLine READ emptyLine CONSTANT)

public:
    explicit MoneyViewModel(QObject *parent = nullptr);
    explicit MoneyViewModel(ITripRepository *repo, QObject *parent = nullptr);

    static MoneyViewModel *create(QQmlEngine *engine, QJSEngine *scriptEngine);

    using CreateAttach = void (*)(MoneyViewModel *);
    static void setCreateAttach(CreateAttach fn);

    void setTripRepository(ITripRepository *repo);
    ITripRepository *tripRepository() const { return m_repo; }

    int totalGbp() const;
    int totalEur() const;
    bool hasForeignCashNeeds() const;
    QVariantList currencyPlans() const;
    QString emptyLine() const;

    Q_INVOKABLE void refresh();

signals:
    void totalsChanged();
    void plansChanged();

private slots:
    void onDaysChanged();

private:
    ITripRepository *m_repo{nullptr};
    QVariantList m_plans;
    int m_totalGbp = 0;
    int m_totalEur = 0;
    bool m_hasForeignCashNeeds = false;

    void recompute();
};
