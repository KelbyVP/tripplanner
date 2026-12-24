#include "MoneyViewModel.h"

#include "AppPaths.h"
#include "CurrencyConverterService.h"
#include "ExpenseCodec.h"
#include "JsonFileStore.h"
#include "MoneyRates.h"
#include "MoneySettleService.h"
#include "PackReader.h"
#include "QmlSingleton.h"
#include "RecordId.h"
#include "SessionInstall.h"
#include "TripGateViewModel.h"
#include "TripRepositorySignals.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QMap>
#include <QStringList>
#include <QVariantMap>
#include <algorithm>
#include <cmath>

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

QJsonObject doubleMapToJson(const QMap<QString, double> &map)
{
    QJsonObject obj;
    for (auto it = map.cbegin(); it != map.cend(); ++it) {
        if (it.value() > 0.0)
            obj.insert(it.key(), it.value());
    }
    return obj;
}

QMap<QString, double> jsonToDoubleMap(const QJsonObject &obj, bool upperKeys)
{
    QMap<QString, double> out;
    for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
        const double val = it.value().toDouble();
        if (val > 0.0) {
            const QString key = upperKeys ? it.key().trimmed().toUpper()
                                          : it.key().trimmed().toLower();
            if (!key.isEmpty())
                out.insert(key, val);
        }
    }
    return out;
}

} // namespace

void MoneyViewModel::connectRateUpdates()
{
    if (CurrencyConverterService *svc = CurrencyConverterService::instance()) {
        connect(svc, &CurrencyConverterService::ratesChanged,
                this, &MoneyViewModel::exchangeChanged, Qt::UniqueConnection);
        connect(svc, &CurrencyConverterService::ratesChanged,
                this, &MoneyViewModel::expensesChanged, Qt::UniqueConnection);
        connect(svc, &CurrencyConverterService::ratesChanged,
                this, &MoneyViewModel::budgetChanged, Qt::UniqueConnection);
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
        instance->setStateStoragePath(AppPaths::appData() + QStringLiteral("/money_state.json"));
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
        connect(m_expenseStore, &ExpenseStore::expensesChanged,
                this, &MoneyViewModel::budgetChanged);
    }
    emit expensesChanged();
    emit budgetChanged();
}

void MoneyViewModel::setStateStoragePath(const QString &path)
{
    const QString trimmed = path.trimmed();
    if (m_stateStoragePath == trimmed)
        return;
    m_stateStoragePath = trimmed;
    loadPersistedState();
    recompute();
    emit budgetChanged();
}

void MoneyViewModel::setActiveTripId(const QString &tripId)
{
    const QString trimmed = tripId.trimmed();
    if (m_activeTripId == trimmed)
        return;
    m_activeTripId = trimmed;
    recompute();
    emit expensesChanged();
    emit budgetChanged();
}

void MoneyViewModel::setTripRepository(ITripRepository *repo)
{
    if (m_repo == repo)
        return;

    if (m_repo)
        disconnect(&m_repo->notifier(), nullptr, this, nullptr);

    m_repo = repo;

    if (m_repo) {
        connect(&m_repo->notifier(), &TripRepositorySignals::changed,
                this, &MoneyViewModel::onDaysChanged);
    }
    recompute();
    emit budgetChanged();
}

QString MoneyViewModel::stateTripKey() const
{
    return m_activeTripId.isEmpty() ? QStringLiteral("_default") : m_activeTripId;
}

MoneyViewModel::TripMoneyState MoneyViewModel::currentTripState() const
{
    return m_tripStates.value(stateTripKey());
}

MoneyViewModel::TripMoneyState &MoneyViewModel::mutableTripState()
{
    return m_tripStates[stateTripKey()];
}

void MoneyViewModel::loadPersistedState()
{
    m_tripStates.clear();
    if (m_stateStoragePath.isEmpty())
        return;
    QJsonObject root;
    if (!JsonFileStore::read(m_stateStoragePath, &root))
        return;

    const QJsonObject tripsObj = root.value(QStringLiteral("trips")).toObject();
    for (auto it = tripsObj.constBegin(); it != tripsObj.constEnd(); ++it) {
        const QJsonObject tObj = it.value().toObject();
        TripMoneyState st;
        st.plannedActivityCash = jsonToDoubleMap(
            tObj.value(QStringLiteral("plannedActivityCash")).toObject(), true);
        st.cashSpent = jsonToDoubleMap(
            tObj.value(QStringLiteral("cashSpent")).toObject(), true);
        st.categoryBudgetsUsd = jsonToDoubleMap(
            tObj.value(QStringLiteral("categoryBudgetsUsd")).toObject(), false);
        st.obcCreditUsd = std::max(0.0, tObj.value(QStringLiteral("obcCreditUsd")).toDouble());

        const QJsonObject ncl = tObj.value(QStringLiteral("ncl")).toObject();
        if (!ncl.isEmpty()) {
            st.voyageDaysOverride = std::max(0, ncl.value(QStringLiteral("voyageDaysOverride")).toInt(0));
            st.partyCount = std::max(1, ncl.value(QStringLiteral("partyCount")).toInt(2));
            st.dailyDrinkPackageUsd = std::max(0.0, ncl.value(QStringLiteral("dailyDrinkPackageUsd")).toDouble(28.50));
            st.cocktailsPerDay = std::max(0.0, ncl.value(QStringLiteral("cocktailsPerDay")).toDouble(2.0));
            st.winePerDay = std::max(0.0, ncl.value(QStringLiteral("winePerDay")).toDouble(1.0));
            st.beerPerDay = std::max(0.0, ncl.value(QStringLiteral("beerPerDay")).toDouble(1.0));
            st.coffeeSodaPerDay = std::max(0.0, ncl.value(QStringLiteral("coffeeSodaPerDay")).toDouble(1.0));
            st.specialtyMeals = std::max(0, ncl.value(QStringLiteral("specialtyMeals")).toInt(2));
            st.diningPackageUsd = std::max(0.0, ncl.value(QStringLiteral("diningPackageUsd")).toDouble(40.0));
            st.alaCarteMealUsd = std::max(0.0, ncl.value(QStringLiteral("alaCarteMealUsd")).toDouble(60.0));
            st.wifiUpgradeDailyUsd = std::max(0.0, ncl.value(QStringLiteral("wifiUpgradeDailyUsd")).toDouble(29.99));
            st.dailyWifiMinutes = std::max(0, ncl.value(QStringLiteral("dailyWifiMinutes")).toInt(45));
            st.includedWifiMinutes = std::max(0, ncl.value(QStringLiteral("includedWifiMinutes")).toInt(150));
            st.dailyServiceChargeUsd = std::max(0.0, ncl.value(QStringLiteral("dailyServiceChargeUsd")).toDouble(20.0));
        }
        m_tripStates.insert(it.key(), st);
    }
}

void MoneyViewModel::savePersistedState() const
{
    if (m_stateStoragePath.isEmpty())
        return;
    QJsonObject tripsObj;
    for (auto it = m_tripStates.cbegin(); it != m_tripStates.cend(); ++it) {
        const TripMoneyState &st = it.value();
        QJsonObject tObj;
        tObj.insert(QStringLiteral("plannedActivityCash"), doubleMapToJson(st.plannedActivityCash));
        tObj.insert(QStringLiteral("cashSpent"), doubleMapToJson(st.cashSpent));
        tObj.insert(QStringLiteral("categoryBudgetsUsd"), doubleMapToJson(st.categoryBudgetsUsd));
        tObj.insert(QStringLiteral("obcCreditUsd"), st.obcCreditUsd);

        QJsonObject ncl;
        ncl.insert(QStringLiteral("voyageDaysOverride"), st.voyageDaysOverride);
        ncl.insert(QStringLiteral("partyCount"), st.partyCount);
        ncl.insert(QStringLiteral("dailyDrinkPackageUsd"), st.dailyDrinkPackageUsd);
        ncl.insert(QStringLiteral("cocktailsPerDay"), st.cocktailsPerDay);
        ncl.insert(QStringLiteral("winePerDay"), st.winePerDay);
        ncl.insert(QStringLiteral("beerPerDay"), st.beerPerDay);
        ncl.insert(QStringLiteral("coffeeSodaPerDay"), st.coffeeSodaPerDay);
        ncl.insert(QStringLiteral("specialtyMeals"), st.specialtyMeals);
        ncl.insert(QStringLiteral("diningPackageUsd"), st.diningPackageUsd);
        ncl.insert(QStringLiteral("alaCarteMealUsd"), st.alaCarteMealUsd);
        ncl.insert(QStringLiteral("wifiUpgradeDailyUsd"), st.wifiUpgradeDailyUsd);
        ncl.insert(QStringLiteral("dailyWifiMinutes"), st.dailyWifiMinutes);
        ncl.insert(QStringLiteral("includedWifiMinutes"), st.includedWifiMinutes);
        ncl.insert(QStringLiteral("dailyServiceChargeUsd"), st.dailyServiceChargeUsd);
        tObj.insert(QStringLiteral("ncl"), ncl);
        tripsObj.insert(it.key(), tObj);
    }
    QJsonObject root;
    root.insert(QStringLiteral("trips"), tripsObj);
    JsonFileStore::write(m_stateStoragePath, root);
}

int MoneyViewModel::totalGbp() const { return m_totalGbp; }
int MoneyViewModel::totalEur() const { return m_totalEur; }
bool MoneyViewModel::hasForeignCashNeeds() const { return m_hasForeignCashNeeds; }
QVariantList MoneyViewModel::currencyPlans() const { return m_plans; }
QString MoneyViewModel::emptyLine() const { return QStringLiteral("No foreign cash needed"); }
QStringList MoneyViewModel::supportedCurrencies() const { return MoneyRates::supportedCurrencies(); }

QString MoneyViewModel::tipLine() const
{
    const double tip = MoneyRates::suggestedTip(m_tipBill, m_tipCurrency, m_tipCategory);
    return QStringLiteral("Tip: %1 %2").arg(MoneyRates::formatFixed(tip), m_tipCurrency);
}

QString MoneyViewModel::totalLine() const
{
    const double tip = MoneyRates::suggestedTip(m_tipBill, m_tipCurrency, m_tipCategory);
    return QStringLiteral("Total: %1 %2").arg(MoneyRates::formatFixed(m_tipBill + tip), m_tipCurrency);
}

QString MoneyViewModel::tipEtiquetteLine() const
{
    return MoneyRates::tipEtiquette(m_tipCurrency, m_tipCategory);
}

QString MoneyViewModel::billLabel() const
{
    return QStringLiteral("Bill (%1)").arg(m_tipCurrency);
}

QString MoneyViewModel::tipWhyLine() const
{
    return QStringLiteral(
        "Tipping rules reflect local customs in port destinations. Round up for taxis; table service is discretionary.");
}

void MoneyViewModel::setTipBill(double bill)
{
    const double clamped = std::max(0.0, bill);
    if (m_tipBill == clamped)
        return;
    m_tipBill = clamped;
    emit tipChanged();
}

void MoneyViewModel::setTipCurrency(const QString &currency)
{
    const QString clean = currency.trimmed().toUpper();
    if (clean.isEmpty() || m_tipCurrency == clean)
        return;
    m_tipCurrency = clean;
    emit tipChanged();
}

void MoneyViewModel::setTipCategory(const QString &category)
{
    const QString clean = category.trimmed().toLower();
    if (clean.isEmpty() || m_tipCategory == clean)
        return;
    m_tipCategory = clean;
    emit tipChanged();
}

QString MoneyViewModel::convertedLine() const
{
    const double converted = MoneyRates::convert(m_exchangeAmount, m_baseCurrency, m_targetCurrency);
    return QStringLiteral("%1 %2  =  %3 %4")
        .arg(MoneyRates::formatFixed(m_exchangeAmount),
             m_baseCurrency,
             MoneyRates::formatFixed(converted),
             m_targetCurrency);
}

QString MoneyViewModel::rateSummaryLine() const
{
    const auto unit = [](const QString &code) {
        return MoneyRates::formatFixed(MoneyRates::convert(1.0, QStringLiteral("USD"), code));
    };
    return QStringLiteral("Rate: 1 USD = %1 EUR \u00b7 %2 GBP \u00b7 %3 CAD")
        .arg(unit(QStringLiteral("EUR")), unit(QStringLiteral("GBP")), unit(QStringLiteral("CAD")));
}

QString MoneyViewModel::exchangeWhyLine() const
{
    return QStringLiteral(
        "Offline baseline rates for planning. Verify live quotes before commercial exchanges.");
}

void MoneyViewModel::setExchangeAmount(double amount)
{
    const double clamped = std::max(0.0, amount);
    if (m_exchangeAmount == clamped)
        return;
    m_exchangeAmount = clamped;
    emit exchangeChanged();
}

void MoneyViewModel::setBaseCurrency(const QString &currency)
{
    const QString clean = currency.trimmed().toUpper();
    if (clean.isEmpty() || m_baseCurrency == clean)
        return;
    m_baseCurrency = clean;
    emit exchangeChanged();
    emit expensesChanged();
}

void MoneyViewModel::setTargetCurrency(const QString &currency)
{
    const QString clean = currency.trimmed().toUpper();
    if (clean.isEmpty() || m_targetCurrency == clean)
        return;
    m_targetCurrency = clean;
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

QStringList MoneyViewModel::expenseCategories() const { return MoneyRates::expenseCategories(); }
QStringList MoneyViewModel::travelerNames() const { return MoneyRates::defaultTravelers(); }
QStringList MoneyViewModel::splitRuleChoices() const { return MoneyRates::splitRuleChoices(); }

QString MoneyViewModel::expensesHeaderLabel() const { return QStringLiteral("EXPENSES"); }
QString MoneyViewModel::settleUpTitle() const { return QStringLiteral("SETTLE UP"); }
QString MoneyViewModel::addExpenseActionLabel() const { return QStringLiteral("Add Expense"); }
QString MoneyViewModel::cashToggleLabel() const { return QStringLiteral("Cash"); }
QString MoneyViewModel::activityCashLabel() const { return QStringLiteral("Planned cash activity"); }
QString MoneyViewModel::cashSpentLabel() const { return QStringLiteral("Record cash spent"); }
QString MoneyViewModel::applyLabel() const { return QStringLiteral("Set"); }
QString MoneyViewModel::recordLabel() const { return QStringLiteral("Log"); }
QString MoneyViewModel::budgetCardTitle() const { return QStringLiteral("BUDGET & NCL BREAK-EVEN"); }
QString MoneyViewModel::nclSectionTitle() const { return QStringLiteral("NCL MORE AT SEA BREAK-EVEN"); }
QString MoneyViewModel::euVatSectionTitle() const { return QStringLiteral("EU WATERS VAT"); }

QVector<ExpenseEntry> MoneyViewModel::activeExpenses() const
{
    return m_expenseStore ? m_expenseStore->forTrip(m_activeTripId) : QVector<ExpenseEntry>{};
}

QVariantList MoneyViewModel::expenses() const
{
    QVariantList out;
    const QVector<ExpenseEntry> list = activeExpenses();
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
        row.insert(QStringLiteral("category"), e.category);
        row.insert(QStringLiteral("paidBy"), e.paidBy);
        row.insert(QStringLiteral("participants"), e.participants);
        row.insert(QStringLiteral("splitRule"), e.splitRule);
        row.insert(QStringLiteral("isCash"), e.isCash);
        row.insert(QStringLiteral("receiptPath"), e.receiptPath);
        const bool hasReceipt = !e.receiptPath.trimmed().isEmpty();
        row.insert(QStringLiteral("hasReceipt"), hasReceipt);
        row.insert(QStringLiteral("receiptBadge"),
                   hasReceipt ? QFileInfo(e.receiptPath).fileName() : QString());
        row.insert(QStringLiteral("amountLine"),
                   QStringLiteral("%1 %2").arg(MoneyRates::formatFixed(e.amount), e.currency));
        row.insert(QStringLiteral("labelLine"),
                   !e.note.trimmed().isEmpty()
                       ? e.note.trimmed()
                       : (!dateStr.isEmpty() ? dateStr : e.currency));

        QStringList metaParts;
        if (!e.category.isEmpty())
            metaParts.append(e.category);
        if (!e.paidBy.isEmpty())
            metaParts.append(e.paidBy);
        if (!e.splitRule.isEmpty())
            metaParts.append(e.splitRule);
        if (e.isCash)
            metaParts.append(QStringLiteral("cash"));
        if (hasReceipt)
            metaParts.append(QStringLiteral("receipt"));
        if (!dateStr.isEmpty() && !e.note.trimmed().isEmpty())
            metaParts.append(dateStr);
        row.insert(QStringLiteral("metaLine"), metaParts.join(QStringLiteral(" \u00b7 ")));
        out.append(row);
    }
    return out;
}

int MoneyViewModel::expenseCount() const
{
    return activeExpenses().size();
}

QString MoneyViewModel::expenseTotalLine() const
{
    const QString target = m_baseCurrency.trimmed().isEmpty()
        ? QStringLiteral("USD")
        : m_baseCurrency.trimmed().toUpper();
    if (!m_expenseStore)
        return QStringLiteral("0.00 %1").arg(target);

    double sum = 0.0;
    for (const ExpenseEntry &e : activeExpenses()) {
        const double converted = MoneyRates::convert(e.amount, e.currency, target);
        if (converted > 0.0 || e.currency == target)
            sum += converted;
    }
    return QStringLiteral("%1 %2").arg(MoneyRates::formatFixed(sum), target);
}

QStringList MoneyViewModel::settleUpLines() const
{
    return MoneySettleService::compute(activeExpenses()).lines;
}

bool MoneyViewModel::hasSettleUp() const
{
    return !settleUpLines().isEmpty();
}

QVariantList MoneyViewModel::travelerBalances() const
{
    QVariantList out;
    const SettleUpSummary summary = MoneySettleService::compute(activeExpenses());
    for (const TravelerBalance &bal : summary.balances) {
        QVariantMap m;
        m.insert(QStringLiteral("traveler"), bal.traveler);
        m.insert(QStringLiteral("paidUsd"), bal.paidUsd);
        m.insert(QStringLiteral("shareUsd"), bal.shareUsd);
        m.insert(QStringLiteral("netUsd"), bal.netUsd);
        out.append(m);
    }
    return out;
}

QString MoneyViewModel::addExpense(double amount, const QString &currency,
                                   const QString &note, const QString &dateIso)
{
    return addDetailedExpense(amount, currency, note, dateIso,
                              QString(), QString(), QStringList(), false, QString(), QString());
}

QString MoneyViewModel::addDetailedExpense(double amount, const QString &currency,
                                           const QString &note, const QString &dateIso,
                                           const QString &category, const QString &paidBy,
                                           const QStringList &participants, bool isCash,
                                           const QString &receiptPath,
                                           const QString &splitRule)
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
    entry.category = category.trimmed().toLower();
    entry.paidBy = paidBy.trimmed();
    entry.participants = ExpenseCodec::cleanParticipantList(participants);
    entry.isCash = isCash;
    entry.receiptPath = receiptPath.trimmed();
    entry.splitRule = splitRule.trimmed().toLower();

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

void MoneyViewModel::setPlannedActivityCash(const QString &currencyCode, double amount)
{
    const QString code = currencyCode.trimmed().toUpper();
    if (code.isEmpty())
        return;
    const double clamped = std::max(0.0, amount);
    TripMoneyState &st = mutableTripState();
    if (clamped <= 0.0)
        st.plannedActivityCash.remove(code);
    else
        st.plannedActivityCash.insert(code, clamped);
    savePersistedState();
    recompute();
}

double MoneyViewModel::plannedActivityCashFor(const QString &currencyCode) const
{
    const QString code = currencyCode.trimmed().toUpper();
    if (code.isEmpty())
        return 0.0;
    return currentTripState().plannedActivityCash.value(code, 0.0);
}

void MoneyViewModel::recordCashSpent(const QString &currencyCode, double amount)
{
    const QString code = currencyCode.trimmed().toUpper();
    if (code.isEmpty() || amount <= 0.0)
        return;
    TripMoneyState &st = mutableTripState();
    st.cashSpent[code] = std::max(0.0, st.cashSpent.value(code, 0.0) + amount);
    savePersistedState();
    recompute();
}

void MoneyViewModel::setCashSpent(const QString &currencyCode, double totalAmount)
{
    const QString code = currencyCode.trimmed().toUpper();
    if (code.isEmpty())
        return;
    const double clamped = std::max(0.0, totalAmount);
    TripMoneyState &st = mutableTripState();
    if (clamped <= 0.0)
        st.cashSpent.remove(code);
    else
        st.cashSpent.insert(code, clamped);
    savePersistedState();
    recompute();
}

double MoneyViewModel::cashSpentFor(const QString &currencyCode) const
{
    const QString code = currencyCode.trimmed().toUpper();
    if (code.isEmpty())
        return 0.0;
    return currentTripState().cashSpent.value(code, 0.0);
}

QString MoneyViewModel::cashRemainingLine(const QString &currencyCode) const
{
    const QString code = currencyCode.trimmed().toUpper();
    if (code.isEmpty())
        return QString();
    const double plannedTotal = static_cast<double>(m_baseCashByCurrency.value(code, 0))
        + plannedActivityCashFor(code);
    const double spent = cashSpentFor(code);
    const double remaining = plannedTotal - spent;
    if (remaining >= -0.005) {
        return QStringLiteral("Spent %1 %2 \u00b7 %3 %2 left")
            .arg(MoneyRates::formatFixed(spent),
                 code,
                 MoneyRates::formatFixed(std::max(0.0, remaining)));
    }
    return QStringLiteral("Spent %1 %2 \u00b7 %3 %2 over")
        .arg(MoneyRates::formatFixed(spent),
             code,
             MoneyRates::formatFixed(-remaining));
}

BudgetEvaluation MoneyViewModel::currentBudgetEvaluation() const
{
    const TripMoneyState st = currentTripState();
    return CruiseBudgetService::evaluateBudget(activeExpenses(),
                                               st.categoryBudgetsUsd,
                                               st.obcCreditUsd);
}

void MoneyViewModel::setCategoryBudgetUsd(const QString &category, double limitUsd)
{
    const QString cat = CruiseBudgetService::normalizeCategory(category);
    const double clamped = std::max(0.0, limitUsd);
    TripMoneyState &st = mutableTripState();
    if (clamped <= 0.0)
        st.categoryBudgetsUsd.remove(cat);
    else
        st.categoryBudgetsUsd.insert(cat, clamped);
    savePersistedState();
    emit budgetChanged();
}

double MoneyViewModel::categoryBudgetUsd(const QString &category) const
{
    const QString cat = CruiseBudgetService::normalizeCategory(category);
    return currentTripState().categoryBudgetsUsd.value(cat, 0.0);
}

QVariantList MoneyViewModel::categoryBudgetRows() const
{
    QVariantList out;
    const BudgetEvaluation ev = currentBudgetEvaluation();
    for (const CategoryBudgetRow &r : ev.categoryRows) {
        QVariantMap m;
        m.insert(QStringLiteral("category"), r.category);
        m.insert(QStringLiteral("limitUsd"), r.limitUsd);
        m.insert(QStringLiteral("actualUsd"), r.actualUsd);
        m.insert(QStringLiteral("remainingUsd"), r.remainingUsd);
        m.insert(QStringLiteral("progress"), r.progress);
        m.insert(QStringLiteral("nearLimit"), r.nearLimit);
        m.insert(QStringLiteral("overLimit"), r.overLimit);
        m.insert(QStringLiteral("summaryLine"), r.summaryLine);
        out.append(m);
    }
    return out;
}

double MoneyViewModel::totalBudgetUsd() const { return currentBudgetEvaluation().totalBudgetUsd; }
double MoneyViewModel::totalActualUsd() const { return currentBudgetEvaluation().totalActualUsd; }
double MoneyViewModel::budgetProgress() const { return currentBudgetEvaluation().overallProgress; }
bool MoneyViewModel::budgetNearLimit() const { return currentBudgetEvaluation().nearLimit; }
bool MoneyViewModel::budgetOverLimit() const { return currentBudgetEvaluation().overLimit; }
QString MoneyViewModel::budgetSummaryLine() const { return currentBudgetEvaluation().budgetSummaryLine; }

double MoneyViewModel::obcCreditUsd() const { return currentTripState().obcCreditUsd; }

void MoneyViewModel::setObcCreditUsd(double creditUsd)
{
    const double clamped = std::max(0.0, creditUsd);
    TripMoneyState &st = mutableTripState();
    if (st.obcCreditUsd == clamped)
        return;
    st.obcCreditUsd = clamped;
    savePersistedState();
    emit budgetChanged();
}

double MoneyViewModel::obcRemainingUsd() const { return currentBudgetEvaluation().obcRemainingUsd; }
QString MoneyViewModel::obcSummaryLine() const { return currentBudgetEvaluation().obcSummaryLine; }

int MoneyViewModel::voyageDays() const
{
    const int overrideDays = currentTripState().voyageDaysOverride;
    if (overrideDays > 0)
        return overrideDays;
    if (m_repo) {
        const int repoDays = m_repo->days().size();
        if (repoDays >= 2)
            return repoDays - 1;
        if (repoDays == 1)
            return 1;
    }
    return 7;
}

void MoneyViewModel::setVoyageDays(int days)
{
    const int clamped = std::max(1, days);
    TripMoneyState &st = mutableTripState();
    if (st.voyageDaysOverride == clamped)
        return;
    st.voyageDaysOverride = clamped;
    savePersistedState();
    emit budgetChanged();
}

int MoneyViewModel::partyCount() const { return currentTripState().partyCount; }

void MoneyViewModel::setPartyCount(int count)
{
    const int clamped = std::max(1, count);
    TripMoneyState &st = mutableTripState();
    if (st.partyCount == clamped)
        return;
    st.partyCount = clamped;
    savePersistedState();
    emit budgetChanged();
}

double MoneyViewModel::dailyDrinkPackageUsd() const { return currentTripState().dailyDrinkPackageUsd; }

void MoneyViewModel::setDailyDrinkPackageUsd(double costUsd)
{
    const double clamped = std::max(0.0, costUsd);
    TripMoneyState &st = mutableTripState();
    if (st.dailyDrinkPackageUsd == clamped)
        return;
    st.dailyDrinkPackageUsd = clamped;
    savePersistedState();
    emit budgetChanged();
}

double MoneyViewModel::cocktailsPerDay() const { return currentTripState().cocktailsPerDay; }

void MoneyViewModel::setCocktailsPerDay(double count)
{
    const double clamped = std::max(0.0, count);
    TripMoneyState &st = mutableTripState();
    if (st.cocktailsPerDay == clamped)
        return;
    st.cocktailsPerDay = clamped;
    savePersistedState();
    emit budgetChanged();
}

double MoneyViewModel::winePerDay() const { return currentTripState().winePerDay; }

void MoneyViewModel::setWinePerDay(double count)
{
    const double clamped = std::max(0.0, count);
    TripMoneyState &st = mutableTripState();
    if (st.winePerDay == clamped)
        return;
    st.winePerDay = clamped;
    savePersistedState();
    emit budgetChanged();
}

double MoneyViewModel::beerPerDay() const { return currentTripState().beerPerDay; }

void MoneyViewModel::setBeerPerDay(double count)
{
    const double clamped = std::max(0.0, count);
    TripMoneyState &st = mutableTripState();
    if (st.beerPerDay == clamped)
        return;
    st.beerPerDay = clamped;
    savePersistedState();
    emit budgetChanged();
}

double MoneyViewModel::coffeeSodaPerDay() const { return currentTripState().coffeeSodaPerDay; }

void MoneyViewModel::setCoffeeSodaPerDay(double count)
{
    const double clamped = std::max(0.0, count);
    TripMoneyState &st = mutableTripState();
    if (st.coffeeSodaPerDay == clamped)
        return;
    st.coffeeSodaPerDay = clamped;
    savePersistedState();
    emit budgetChanged();
}

DrinkPackageInput MoneyViewModel::currentDrinkInput() const
{
    const TripMoneyState st = currentTripState();
    DrinkPackageInput in;
    in.voyageDays = voyageDays();
    in.partyCount = st.partyCount;
    in.dailyPackageCostPerPersonUsd = st.dailyDrinkPackageUsd;
    in.cocktailsPerDay = st.cocktailsPerDay;
    in.winePerDay = st.winePerDay;
    in.beerPerDay = st.beerPerDay;
    in.coffeeSodaPerDay = st.coffeeSodaPerDay;
    return in;
}

QString MoneyViewModel::drinkPackageVerdictLine() const
{
    return CruiseBudgetService::evaluateDrinkPackage(currentDrinkInput()).verdictLine;
}

QString MoneyViewModel::drinkPackageDetailLine() const
{
    return CruiseBudgetService::evaluateDrinkPackage(currentDrinkInput()).detailLine;
}

QString MoneyViewModel::voyagePartyLine() const
{
    return QStringLiteral("Voyage: %1 days \u00b7 Party: %2")
        .arg(QString::number(voyageDays()), QString::number(partyCount()));
}

QString MoneyViewModel::drinkMixLine() const
{
    const TripMoneyState st = currentTripState();
    return QStringLiteral("Daily per guest: %1 cocktails \u00b7 %2 wine \u00b7 %3 beer \u00b7 %4 coffee/soda")
        .arg(QString::number(st.cocktailsPerDay, 'g', 3),
             QString::number(st.winePerDay, 'g', 3),
             QString::number(st.beerPerDay, 'g', 3),
             QString::number(st.coffeeSodaPerDay, 'g', 3));
}

int MoneyViewModel::specialtyMeals() const { return currentTripState().specialtyMeals; }

void MoneyViewModel::setSpecialtyMeals(int meals)
{
    const int clamped = std::max(0, meals);
    TripMoneyState &st = mutableTripState();
    if (st.specialtyMeals == clamped)
        return;
    st.specialtyMeals = clamped;
    savePersistedState();
    emit budgetChanged();
}

double MoneyViewModel::diningPackageUsd() const { return currentTripState().diningPackageUsd; }

void MoneyViewModel::setDiningPackageUsd(double costUsd)
{
    const double clamped = std::max(0.0, costUsd);
    TripMoneyState &st = mutableTripState();
    if (st.diningPackageUsd == clamped)
        return;
    st.diningPackageUsd = clamped;
    savePersistedState();
    emit budgetChanged();
}

double MoneyViewModel::alaCarteMealUsd() const { return currentTripState().alaCarteMealUsd; }

void MoneyViewModel::setAlaCarteMealUsd(double costUsd)
{
    const double clamped = std::max(0.0, costUsd);
    TripMoneyState &st = mutableTripState();
    if (st.alaCarteMealUsd == clamped)
        return;
    st.alaCarteMealUsd = clamped;
    savePersistedState();
    emit budgetChanged();
}

DiningWifiInput MoneyViewModel::currentDiningWifiInput() const
{
    const TripMoneyState st = currentTripState();
    DiningWifiInput in;
    in.voyageDays = voyageDays();
    in.partyCount = st.partyCount;
    in.specialtyMeals = st.specialtyMeals;
    in.diningPackagePerPersonUsd = st.diningPackageUsd;
    in.alaCarteMealUsd = st.alaCarteMealUsd;
    in.wifiUpgradePerDayUsd = st.wifiUpgradeDailyUsd;
    in.dailyWifiMinutes = st.dailyWifiMinutes;
    in.includedFreeAtSeaMinutes = st.includedWifiMinutes;
    in.dailyServiceChargePerPersonUsd = st.dailyServiceChargeUsd;
    return in;
}

QString MoneyViewModel::diningVerdictLine() const
{
    return CruiseBudgetService::evaluateDiningAndWifi(currentDiningWifiInput()).diningVerdictLine;
}

double MoneyViewModel::wifiUpgradeDailyUsd() const { return currentTripState().wifiUpgradeDailyUsd; }

void MoneyViewModel::setWifiUpgradeDailyUsd(double costUsd)
{
    const double clamped = std::max(0.0, costUsd);
    TripMoneyState &st = mutableTripState();
    if (st.wifiUpgradeDailyUsd == clamped)
        return;
    st.wifiUpgradeDailyUsd = clamped;
    savePersistedState();
    emit budgetChanged();
}

int MoneyViewModel::dailyWifiMinutes() const { return currentTripState().dailyWifiMinutes; }

void MoneyViewModel::setDailyWifiMinutes(int minutes)
{
    const int clamped = std::max(0, minutes);
    TripMoneyState &st = mutableTripState();
    if (st.dailyWifiMinutes == clamped)
        return;
    st.dailyWifiMinutes = clamped;
    savePersistedState();
    emit budgetChanged();
}

int MoneyViewModel::includedWifiMinutes() const { return currentTripState().includedWifiMinutes; }

void MoneyViewModel::setIncludedWifiMinutes(int minutes)
{
    const int clamped = std::max(0, minutes);
    TripMoneyState &st = mutableTripState();
    if (st.includedWifiMinutes == clamped)
        return;
    st.includedWifiMinutes = clamped;
    savePersistedState();
    emit budgetChanged();
}

QString MoneyViewModel::wifiVerdictLine() const
{
    return CruiseBudgetService::evaluateDiningAndWifi(currentDiningWifiInput()).wifiVerdictLine;
}

double MoneyViewModel::dailyServiceChargeUsd() const { return currentTripState().dailyServiceChargeUsd; }

void MoneyViewModel::setDailyServiceChargeUsd(double costUsd)
{
    const double clamped = std::max(0.0, costUsd);
    TripMoneyState &st = mutableTripState();
    if (st.dailyServiceChargeUsd == clamped)
        return;
    st.dailyServiceChargeUsd = clamped;
    savePersistedState();
    emit budgetChanged();
}

QString MoneyViewModel::serviceChargeLine() const
{
    return CruiseBudgetService::evaluateDiningAndWifi(currentDiningWifiInput()).serviceChargeLine;
}

QString MoneyViewModel::diningWifiMixLine() const
{
    const TripMoneyState st = currentTripState();
    return QStringLiteral("Specialty meals: %1 \u00b7 Wi-Fi: %2 min/day (%3 min included)")
        .arg(QString::number(st.specialtyMeals),
             QString::number(st.dailyWifiMinutes),
             QString::number(st.includedWifiMinutes));
}

bool MoneyViewModel::euVatAppliesVoyageWide() const
{
    const QVector<DayRow> days = m_repo ? m_repo->days() : QVector<DayRow>{};
    return CruiseBudgetService::evaluateEuVat(days).appliesVoyageWide;
}

QString MoneyViewModel::euVatAdvisoryLine() const
{
    const QVector<DayRow> days = m_repo ? m_repo->days() : QVector<DayRow>{};
    return CruiseBudgetService::evaluateEuVat(days).advisoryLine;
}

void MoneyViewModel::refresh()
{
    if (m_repo)
        m_repo->refresh();
}

void MoneyViewModel::onDaysChanged()
{
    recompute();
    emit budgetChanged();
}

void MoneyViewModel::recompute()
{
    m_plans.clear();
    m_baseCashByCurrency.clear();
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

    const TripMoneyState tripSt = currentTripState();
    for (auto it = groups.cbegin(); it != groups.cend(); ++it)
        m_baseCashByCurrency.insert(it.key(), qRound(it.value().amount));

    if (groups.contains(QStringLiteral("GBP"))) {
        m_totalGbp = qRound(groups[QStringLiteral("GBP")].amount
                            + tripSt.plannedActivityCash.value(QStringLiteral("GBP"), 0.0));
    }
    if (groups.contains(QStringLiteral("EUR"))) {
        m_totalEur = qRound(groups[QStringLiteral("EUR")].amount
                            + tripSt.plannedActivityCash.value(QStringLiteral("EUR"), 0.0));
    }

    for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
        const QString code = it.key();
        const auto &data = it.value();
        const int baseEstimated = qRound(data.amount);
        const int activityAddOn = qRound(tripSt.plannedActivityCash.value(code, 0.0));
        const int estimated = baseEstimated + activityAddOn;
        const int tours = qRound(data.markets);
        const int taxis = qRound(data.taxis);
        const int tips = qRound(data.tips);
        const int reserve = baseEstimated - (tours + taxis + tips);

        QVariantMap breakdown;
        breakdown[QStringLiteral("tours")] = tours;
        breakdown[QStringLiteral("taxis")] = taxis;
        breakdown[QStringLiteral("tips")] = tips;
        breakdown[QStringLiteral("reserve")] = reserve;
        if (activityAddOn > 0)
            breakdown[QStringLiteral("activities")] = activityAddOn;

        const double shareDenom = static_cast<double>(std::max(1, estimated));
        QStringList guidance;
        guidance << QStringLiteral("Markets: %1%2").arg(data.symbol, QString::number(tours));
        guidance << QStringLiteral("Taxis: %1%2").arg(data.symbol, QString::number(taxis));
        guidance << QStringLiteral("Tips: %1%2").arg(data.symbol, QString::number(tips));
        guidance << QStringLiteral("Reserve: %1%2").arg(data.symbol, QString::number(reserve));
        if (activityAddOn > 0)
            guidance << QStringLiteral("Activities: %1%2").arg(data.symbol, QString::number(activityAddOn));

        QVariantMap plan;
        plan[QStringLiteral("currencyCode")] = code;
        plan[QStringLiteral("currencySymbol")] = data.symbol;
        plan[QStringLiteral("portNames")] = data.portNames;
        plan[QStringLiteral("estimatedAmount")] = estimated;
        plan[QStringLiteral("portDays")] = data.portDays;
        plan[QStringLiteral("breakdown")] = breakdown;
        plan[QStringLiteral("targetLine")] = data.symbol + QString::number(estimated);
        plan[QStringLiteral("dayCountLine")] = QStringLiteral("%1 port days").arg(data.portDays);
        plan[QStringLiteral("portLine")] = data.portNames.join(QStringLiteral(" \u00b7 "));
        plan[QStringLiteral("guidanceRows")] = guidance;
        plan[QStringLiteral("toursShare")] = tours / shareDenom;
        plan[QStringLiteral("taxisShare")] = taxis / shareDenom;
        plan[QStringLiteral("tipsShare")] = tips / shareDenom;
        plan[QStringLiteral("reserveShare")] = (reserve + activityAddOn) / shareDenom;
        plan[QStringLiteral("plannedActivityCash")] = tripSt.plannedActivityCash.value(code, 0.0);
        plan[QStringLiteral("cashSpent")] = tripSt.cashSpent.value(code, 0.0);
        plan[QStringLiteral("activityLine")] = QStringLiteral("Planned activities: %1%2")
                                                   .arg(data.symbol, QString::number(activityAddOn));
        plan[QStringLiteral("reconciliationLine")] = cashRemainingLine(code);
        m_plans.append(plan);
    }

    emit totalsChanged();
    emit plansChanged();
}
