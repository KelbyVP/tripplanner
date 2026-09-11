#include "money_view_model.h"

#include "TripRepositorySignals.h"

#include <QMap>
#include <QVariantMap>

namespace {
MoneyViewModel::CreateAttach g_moneyAttach = nullptr;
}

MoneyViewModel::MoneyViewModel(QObject *parent)
    : QObject(parent), m_repo(nullptr)
{
    recompute();
}

MoneyViewModel::MoneyViewModel(ITripRepository *repo, QObject *parent)
    : QObject(parent), m_repo(repo)
{
    if (m_repo) {
        connect(&m_repo->notifier(), &TripRepositorySignals::changed,
                this, &MoneyViewModel::onDaysChanged);
    }
    recompute();
}

MoneyViewModel *MoneyViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    static MoneyViewModel *instance = nullptr;
    if (!instance) {
        instance = new MoneyViewModel(engine);
        if (g_moneyAttach) {
            g_moneyAttach(instance);
        }
    }
    QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
    return instance;
}

void MoneyViewModel::setCreateAttach(CreateAttach fn)
{
    g_moneyAttach = fn;
}

void MoneyViewModel::setTripRepository(ITripRepository *repo)
{
    if (m_repo == repo)
        return;

    if (m_repo) {
        disconnect(&m_repo->notifier(), nullptr, this, nullptr);
    }

    m_repo = repo;

    if (m_repo) {
        connect(&m_repo->notifier(), &TripRepositorySignals::changed,
                this, &MoneyViewModel::onDaysChanged);
    }
    recompute();
}

int MoneyViewModel::totalGbp() const { return m_totalGbp; }
int MoneyViewModel::totalEur() const { return m_totalEur; }
bool MoneyViewModel::hasForeignCashNeeds() const { return m_hasForeignCashNeeds; }
QVariantList MoneyViewModel::currencyPlans() const { return m_plans; }
QString MoneyViewModel::emptyLine() const { return QStringLiteral("No foreign cash needed"); }

void MoneyViewModel::refresh()
{
    if (m_repo)
        m_repo->refresh();
}

void MoneyViewModel::onDaysChanged()
{
    recompute();
}

void MoneyViewModel::recompute()
{
    m_plans.clear();
    m_totalGbp = 0;
    m_totalEur = 0;
    m_hasForeignCashNeeds = false;

    if (!m_repo) {
        emit totalsChanged();
        emit plansChanged();
        return;
    }

    struct CurrencyData {
        QString symbol;
        int estimatedAmount = 0;
        QStringList portNames;
        int portDays = 0;
        int dailyRate = 0;
    };

    QMap<QString, CurrencyData> groups;

    for (const auto &day : m_repo->days()) {
        QString c = day.country.trimmed();
        bool isPortDay = (day.kind == "port" || day.kind == "disembark");
        
        QString curr;
        QString sym;
        int rate = 0;
        if (c == "UK territory" || c == "Gibraltar") {
            curr = "GBP"; sym = "£"; rate = 100;
        } else if (c == "Spain" || c == "Portugal") {
            curr = "EUR"; sym = "€"; rate = 75;
        } else if (c == "Canada") {
            curr = "CAD"; sym = "$"; rate = 120;
        } else {
            curr = "USD"; sym = "$"; rate = 0;
        }

        if (curr != "USD") {
            m_hasForeignCashNeeds = true;
        }

        auto &g = groups[curr];
        g.symbol = sym;
        g.dailyRate = rate;
        
        if (!day.portName.isEmpty() && !g.portNames.contains(day.portName) && day.kind != "sea") {
            g.portNames.append(day.portName);
        }

        if (isPortDay) {
            g.portDays++;
        }
    }

    if (groups.contains("CAD")) groups["CAD"].estimatedAmount = groups["CAD"].portDays * groups["CAD"].dailyRate;
    if (groups.contains("EUR")) groups["EUR"].estimatedAmount = groups["EUR"].portDays * groups["EUR"].dailyRate;
    if (groups.contains("GBP")) groups["GBP"].estimatedAmount = groups["GBP"].portDays * groups["GBP"].dailyRate;
    if (groups.contains("USD")) groups["USD"].estimatedAmount = 0;

    m_totalGbp = groups.contains("GBP") ? groups["GBP"].estimatedAmount : 0;
    m_totalEur = groups.contains("EUR") ? groups["EUR"].estimatedAmount : 0;

    for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
        // Filter out USD from foreign cash plans
        if (it.key() == "USD")
            continue;

        const auto &data = it.value();
        int tours = static_cast<int>(data.portDays * (data.dailyRate * 0.5));
        int taxis = static_cast<int>(data.portDays * (data.dailyRate * 0.25));
        int tips = static_cast<int>(data.portDays * (data.dailyRate * 0.125));
        int reserve = data.estimatedAmount - (tours + taxis + tips);

        QVariantMap breakdown;
        breakdown["tours"] = tours;
        breakdown["taxis"] = taxis;
        breakdown["tips"] = tips;
        breakdown["reserve"] = reserve;

        QVariantMap plan;
        plan["currencyCode"] = it.key();
        plan["currencySymbol"] = data.symbol;
        plan["portNames"] = data.portNames;
        plan["estimatedAmount"] = data.estimatedAmount;
        plan["portDays"] = data.portDays;
        plan["breakdown"] = breakdown;
        m_plans.append(plan);
    }

    emit totalsChanged();
    emit plansChanged();
}

