#include "money_view_model.h"

#include "TripRepositorySignals.h"

#include <QMap>
#include <QVariantMap>

MoneyViewModel::MoneyViewModel(ITripRepository *repo, QObject *parent)
    : QObject(parent), m_repo(repo)
{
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
    };

    QMap<QString, CurrencyData> groups;

    for (const auto &day : m_repo->days()) {
        QString c = day.country.trimmed();
        bool isPortDay = (day.kind == "port" || day.kind == "disembark");
        
        QString curr;
        QString sym;
        if (c == "UK territory" || c == "Gibraltar") {
            curr = "GBP"; sym = "£";
        } else if (c == "Spain" || c == "Portugal") {
            curr = "EUR"; sym = "€";
        } else if (c == "Canada") {
            curr = "CAD"; sym = "$";
        } else {
            curr = "USD"; sym = "$";
        }

        if (curr != "USD") {
            m_hasForeignCashNeeds = true;
        }

        auto &g = groups[curr];
        g.symbol = sym;
        
        if (!day.portName.isEmpty() && !g.portNames.contains(day.portName) && day.kind != "sea") {
            g.portNames.append(day.portName);
        }

        if (isPortDay) {
            g.portDays++;
        }
    }

    if (groups.contains("CAD")) groups["CAD"].estimatedAmount = groups["CAD"].portDays * 120;
    if (groups.contains("EUR")) groups["EUR"].estimatedAmount = groups["EUR"].portDays * 75;
    if (groups.contains("GBP")) groups["GBP"].estimatedAmount = groups["GBP"].portDays * 100;
    if (groups.contains("USD")) groups["USD"].estimatedAmount = 0;

    m_totalGbp = groups.contains("GBP") ? groups["GBP"].estimatedAmount : 0;
    m_totalEur = groups.contains("EUR") ? groups["EUR"].estimatedAmount : 0;

    for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
        QVariantMap plan;
        plan["currencyCode"] = it.key();
        plan["currencySymbol"] = it.value().symbol;
        plan["portNames"] = it.value().portNames;
        plan["estimatedAmount"] = it.value().estimatedAmount;
        m_plans.append(plan);
    }

    emit totalsChanged();
    emit plansChanged();
}
