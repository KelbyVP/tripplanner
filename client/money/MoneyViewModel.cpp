#include "MoneyViewModel.h"
#include "CurrencyConverterService.h"
#include "QmlSingleton.h"
#include "SessionInstall.h"

#include "PackReader.h"
#include "RecordId.h"
#include "TripGateViewModel.h"
#include "TripRepositorySignals.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QMap>
#include <QStringList>
#include <QVariantMap>
#include <algorithm>

// Qt's Q_INIT_RESOURCE declares inside the calling namespace; these callers sit in an anonymous one.
int qInitResources_cashdefaults();
int qInitResources_currencyrates();
int qInitResources_vocabularypack();

namespace {

const QJsonObject &cashPack()
{
    static const QJsonObject pack = [] {
        ::qInitResources_cashdefaults();
        const PackRead read = PackReader::shipped(QStringLiteral(
            ":/qt/qml/TripPlanner/kit/data/cash_defaults/packs/2026.08.1.json"));
        // A pack compiled into the binary that will not read is a broken build, not a state.
        Q_ASSERT(read.ok());
        return read.document.object();
    }();
    return pack;
}

const QJsonObject &vocabularyPack()
{
    static const QJsonObject pack = [] {
        ::qInitResources_vocabularypack();
        const PackRead read = PackReader::shipped(QStringLiteral(
            ":/qt/qml/TripPlanner/kit/data/vocabulary/packs/2026.09.1.json"));
        // A pack compiled into the binary that will not read is a broken build, not a state.
        Q_ASSERT(read.ok());
        return read.document.object();
    }();
    return pack;
}

const QJsonObject &ratePack()
{
    static const QJsonObject pack = [] {
        ::qInitResources_currencyrates();
        const PackRead read = PackReader::shipped(QStringLiteral(
            ":/qt/qml/TripPlanner/kit/data/currency_rates/packs/2026.09.1.json"));
        // A pack compiled into the binary that will not read is a broken build, not a state.
        Q_ASSERT(read.ok());
        return read.document.object();
    }();
    return pack;
}

bool spendsLocalCash(const QString &kind)
{
    return vocabularyPack()
        .value(QStringLiteral("day_kind_flags"))
        .toObject()
        .value(kind)
        .toObject()
        .value(QStringLiteral("spends_local_cash"))
        .toBool();
}

QString normalizeCountry(const QString &raw)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty())
        return {};
    const QJsonObject countries = cashPack().value(QStringLiteral("countries")).toObject();
    for (auto it = countries.constBegin(); it != countries.constEnd(); ++it) {
        if (it.key().compare(trimmed, Qt::CaseInsensitive) == 0)
            return it.key();
    }
    const QJsonObject aliases = cashPack().value(QStringLiteral("country_aliases")).toObject();
    for (auto it = aliases.constBegin(); it != aliases.constEnd(); ++it) {
        if (it.key().compare(trimmed, Qt::CaseInsensitive) == 0)
            return it.value().toString();
    }
    return {};
}

} // namespace

void MoneyViewModel::connectRateUpdates()
{
    if (CurrencyConverterService *svc = CurrencyConverterService::instance()) {
        connect(svc, &CurrencyConverterService::ratesChanged,
                this, &MoneyViewModel::exchangeChanged, Qt::UniqueConnection);
        connect(svc, &CurrencyConverterService::ratesChanged,
                this, &MoneyViewModel::expensesChanged, Qt::UniqueConnection);
    }
}

MoneyViewModel::MoneyViewModel(QObject *parent)
    : QObject(parent), m_repo(nullptr)
{
    connectRateUpdates();
    recompute();
}

MoneyViewModel::MoneyViewModel(ITripRepository *repo, QObject *parent)
    : QObject(parent), m_repo(repo)
{
    connectRateUpdates();
    if (m_repo) {
        connect(&m_repo->notifier(), &TripRepositorySignals::changed,
                this, &MoneyViewModel::onDaysChanged);
    }
    recompute();
}

double MoneyViewModel::lineAmount(const QJsonObject &line, int partySize, int portDays)
{
    const double unitAmount = line.value(QStringLiteral("unit_amount")).toDouble();
    const QString unit = line.value(QStringLiteral("unit")).toString(QStringLiteral("flat"));
    if (unit == QLatin1String("per_person"))
        return unitAmount * partySize;
    if (unit == QLatin1String("per_port_day"))
        return unitAmount * portDays;
    if (unit == QLatin1String("per_person_per_port_day"))
        return unitAmount * partySize * portDays;
    return unitAmount;
}

MoneyViewModel *MoneyViewModel::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<MoneyViewModel>(engine, [] {
        auto *instance = new MoneyViewModel(static_cast<QObject *>(nullptr));
        instance->setExpenseStore(ExpenseStore::defaultStore());
        if (TripGateViewModel *gate = TripGateViewModel::instance()) {
            instance->setActiveTripId(gate->activeTripId());
            QObject::connect(gate, &TripGateViewModel::tripActivated, instance,
                             [instance](const QString &tripId) {
                                 instance->setActiveTripId(tripId);
                             });
        }
        SessionInstall::fire(instance);
        return instance;
    });
}

void MoneyViewModel::setExpenseStore(ExpenseStore *store)
{
    if (m_expenseStore == store)
        return;
    if (m_expenseStore)
        disconnect(m_expenseStore, nullptr, this, nullptr);
    m_expenseStore = store;
    if (m_expenseStore) {
        connect(m_expenseStore, &ExpenseStore::expensesChanged,
                this, &MoneyViewModel::expensesChanged);
    }
    emit expensesChanged();
}

void MoneyViewModel::setActiveTripId(const QString &tripId)
{
    const QString trimmed = tripId.trimmed();
    if (m_activeTripId == trimmed)
        return;
    m_activeTripId = trimmed;
    emit expensesChanged();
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

namespace {

QString moneyFixed(double value)
{
    return QString::number(value, 'f', 2);
}

CurrencyConverterService &rates()
{
    static CurrencyConverterService service(nullptr);
    return service;
}

} // namespace

QString MoneyViewModel::tipLine() const
{
    const double tip = rates().suggestedTip(m_tipBill, m_tipCurrency, m_tipCategory);
    return QStringLiteral("Tip: %1 %2").arg(moneyFixed(tip), m_tipCurrency);
}

QString MoneyViewModel::totalLine() const
{
    const double tip = rates().suggestedTip(m_tipBill, m_tipCurrency, m_tipCategory);
    return QStringLiteral("Total: %1 %2").arg(moneyFixed(m_tipBill + tip), m_tipCurrency);
}

void MoneyViewModel::setTipBill(double bill)
{
    if (m_tipBill == bill)
        return;
    m_tipBill = bill;
    emit tipChanged();
}

void MoneyViewModel::setTipCurrency(const QString &currency)
{
    if (m_tipCurrency == currency)
        return;
    m_tipCurrency = currency;
    emit tipChanged();
}

void MoneyViewModel::setTipCategory(const QString &category)
{
    if (m_tipCategory == category)
        return;
    m_tipCategory = category;
    emit tipChanged();
}

QString MoneyViewModel::convertedLine() const
{
    const double converted = rates().convert(m_exchangeAmount, m_baseCurrency, m_targetCurrency);
    return QStringLiteral("%1 %2  =  %3 %4")
        .arg(moneyFixed(m_exchangeAmount), m_baseCurrency, moneyFixed(converted), m_targetCurrency);
}

QString MoneyViewModel::rateSummaryLine() const
{
    const auto unit = [](const QString &code) {
        return moneyFixed(rates().convert(1.0, QStringLiteral("USD"), code));
    };
    return QStringLiteral("Rate: 1 USD = %1 EUR \u00b7 %2 GBP \u00b7 %3 CAD")
        .arg(unit(QStringLiteral("EUR")), unit(QStringLiteral("GBP")), unit(QStringLiteral("CAD")));
}

void MoneyViewModel::setExchangeAmount(double amount)
{
    if (m_exchangeAmount == amount)
        return;
    m_exchangeAmount = amount;
    emit exchangeChanged();
}

void MoneyViewModel::setBaseCurrency(const QString &currency)
{
    if (m_baseCurrency == currency)
        return;
    m_baseCurrency = currency;
    emit exchangeChanged();
    emit expensesChanged();
}

void MoneyViewModel::setTargetCurrency(const QString &currency)
{
    if (m_targetCurrency == currency)
        return;
    m_targetCurrency = currency;
    emit exchangeChanged();
}

void MoneyViewModel::swapExchangeCurrencies()
{
    const QString held = m_baseCurrency;
    m_baseCurrency = m_targetCurrency;
    m_targetCurrency = held;
    emit exchangeChanged();
    emit expensesChanged();
}

QVariantList MoneyViewModel::expenses() const
{
    QVariantList out;
    if (!m_expenseStore)
        return out;
    const QVector<ExpenseEntry> list = m_expenseStore->forTrip(m_activeTripId);
    out.reserve(list.size());
    for (const ExpenseEntry &e : list) {
        QVariantMap row;
        row.insert(QStringLiteral("id"), e.id);
        row.insert(QStringLiteral("tripId"), e.tripId);
        row.insert(QStringLiteral("amount"), e.amount);
        row.insert(QStringLiteral("currency"), e.currency);
        row.insert(QStringLiteral("note"), e.note);
        const QString dateStr = e.date.isValid() ? e.date.toString(Qt::ISODate) : QString();
        row.insert(QStringLiteral("dateIso"), dateStr);
        row.insert(QStringLiteral("amountLine"),
                   QStringLiteral("%1 %2").arg(moneyFixed(e.amount), e.currency));
        row.insert(QStringLiteral("labelLine"),
                   !e.note.trimmed().isEmpty()
                       ? e.note.trimmed()
                       : (!dateStr.isEmpty() ? dateStr : e.currency));
        out.append(row);
    }
    return out;
}

int MoneyViewModel::expenseCount() const
{
    return m_expenseStore ? m_expenseStore->forTrip(m_activeTripId).size() : 0;
}

QString MoneyViewModel::expenseTotalLine() const
{
    const QString target = m_baseCurrency.trimmed().isEmpty()
        ? QStringLiteral("USD")
        : m_baseCurrency.trimmed().toUpper();
    if (!m_expenseStore)
        return QStringLiteral("0.00 %1").arg(target);

    double sum = 0.0;
    for (const ExpenseEntry &e : m_expenseStore->forTrip(m_activeTripId)) {
        const double converted = rates().convert(e.amount, e.currency, target);
        if (converted > 0.0 || e.currency == target)
            sum += converted;
    }
    return QStringLiteral("%1 %2").arg(moneyFixed(sum), target);
}

QString MoneyViewModel::addExpense(double amount, const QString &currency,
                                   const QString &note, const QString &dateIso)
{
    if (!m_expenseStore || amount <= 0.0)
        return {};
    const QString cleanCurr = currency.trimmed().isEmpty()
        ? QStringLiteral("USD")
        : currency.trimmed().toUpper();

    ExpenseEntry entry;
    entry.id = newPbRecordId();
    entry.tripId = m_activeTripId;
    entry.amount = amount;
    entry.currency = cleanCurr;
    entry.note = note.trimmed();
    QDate parsed = !dateIso.trimmed().isEmpty()
        ? QDate::fromString(dateIso.trimmed().left(10), Qt::ISODate)
        : QDate();
    if (!parsed.isValid() && m_repo && m_repo->visibleDay())
        parsed = m_repo->visibleDay()->date;
    if (!parsed.isValid())
        parsed = QDate::currentDate();
    entry.date = parsed;
    m_expenseStore->saveExpense(entry);
    return entry.id;
}

void MoneyViewModel::removeExpense(const QString &expenseId)
{
    if (!m_expenseStore || expenseId.trimmed().isEmpty())
        return;
    m_expenseStore->removeExpense(expenseId.trimmed());
}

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

    struct CountryTally {
        int portDays = 0;
        QStringList portNames;
    };
    struct CurrencyData {
        QString symbol;
        double amount = 0;
        QStringList portNames;
        int portDays = 0;
        double markets = 0;
        double taxis = 0;
        double tips = 0;
    };

    const QJsonObject countries = cashPack().value(QStringLiteral("countries")).toObject();
    const QString home = cashPack().value(QStringLiteral("home_currency")).toString(QStringLiteral("USD"));
    const int partySize = cashPack().value(QStringLiteral("default_party_size")).toInt(2);
    const int party = partySize > 0 ? partySize : 1;
    const QJsonObject symbols = ratePack().value(QStringLiteral("symbols")).toObject();

    QMap<QString, CountryTally> byCountry;
    for (const auto &day : m_repo->days()) {
        if (!spendsLocalCash(day.kind))
            continue;
        const QString country = normalizeCountry(day.country);
        if (country.isEmpty() || !countries.contains(country))
            continue;
        auto &tally = byCountry[country];
        tally.portDays++;
        if (!day.portName.isEmpty() && !tally.portNames.contains(day.portName))
            tally.portNames.append(day.portName);
    }

    QMap<QString, CurrencyData> groups;
    for (auto it = byCountry.cbegin(); it != byCountry.cend(); ++it) {
        const QJsonObject cfg = countries.value(it.key()).toObject();
        if (cfg.value(QStringLiteral("include_in_bank_order")).toBool(true) == false)
            continue;
        const QString currency = cfg.value(QStringLiteral("currency")).toString();
        if (currency.isEmpty() || currency == home)
            continue;
        m_hasForeignCashNeeds = true;
        auto &group = groups[currency];
        group.symbol = symbols.value(currency).toString();
        group.portDays += it.value().portDays;
        for (const QString &name : it.value().portNames) {
            if (!group.portNames.contains(name))
                group.portNames.append(name);
        }
        const QJsonArray lines = cfg.value(QStringLiteral("lines")).toArray();
        for (const QJsonValue &row : lines) {
            const QJsonObject line = row.toObject();
            const double amount = lineAmount(line, party, it.value().portDays);
            group.amount += amount;
            const QString category = line.value(QStringLiteral("category")).toString();
            if (category == QLatin1String("markets"))
                group.markets += amount;
            else if (category == QLatin1String("taxi"))
                group.taxis += amount;
            else if (category == QLatin1String("tips"))
                group.tips += amount;
        }
    }

    m_totalGbp = groups.contains(QStringLiteral("GBP")) ? qRound(groups[QStringLiteral("GBP")].amount) : 0;
    m_totalEur = groups.contains(QStringLiteral("EUR")) ? qRound(groups[QStringLiteral("EUR")].amount) : 0;

    for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
        const auto &data = it.value();
        const int estimated = qRound(data.amount);
        const int tours = qRound(data.markets);
        const int taxis = qRound(data.taxis);
        const int tips = qRound(data.tips);
        const int reserve = estimated - (tours + taxis + tips);

        QVariantMap breakdown;
        breakdown[QStringLiteral("tours")] = tours;
        breakdown[QStringLiteral("taxis")] = taxis;
        breakdown[QStringLiteral("tips")] = tips;
        breakdown[QStringLiteral("reserve")] = reserve;

        const double shareDenom = static_cast<double>(std::max(1, estimated));
        QStringList guidance;
        guidance << QStringLiteral("Markets: %1%2").arg(data.symbol, QString::number(tours));
        guidance << QStringLiteral("Taxis: %1%2").arg(data.symbol, QString::number(taxis));
        guidance << QStringLiteral("Tips: %1%2").arg(data.symbol, QString::number(tips));
        guidance << QStringLiteral("Reserve: %1%2").arg(data.symbol, QString::number(reserve));

        QVariantMap plan;
        plan[QStringLiteral("currencyCode")] = it.key();
        plan[QStringLiteral("currencySymbol")] = data.symbol;
        plan[QStringLiteral("portNames")] = data.portNames;
        plan[QStringLiteral("estimatedAmount")] = estimated;
        plan[QStringLiteral("portDays")] = data.portDays;
        plan[QStringLiteral("breakdown")] = breakdown;
        plan[QStringLiteral("targetLine")] = data.symbol + QString::number(estimated);
        plan[QStringLiteral("dayCountLine")] = QStringLiteral("%1 port days").arg(data.portDays);
        plan[QStringLiteral("portLine")] = data.portNames.join(QStringLiteral(" · "));
        plan[QStringLiteral("guidanceRows")] = guidance;
        plan[QStringLiteral("toursShare")] = tours / shareDenom;
        plan[QStringLiteral("taxisShare")] = taxis / shareDenom;
        plan[QStringLiteral("tipsShare")] = tips / shareDenom;
        plan[QStringLiteral("reserveShare")] = reserve / shareDenom;
        m_plans.append(plan);
    }

    emit totalsChanged();
    emit plansChanged();
}

