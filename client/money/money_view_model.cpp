#include "money_view_model.h"

#include "PackReader.h"
#include "TripRepositorySignals.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QMap>
#include <QVariantMap>

namespace {

const QJsonObject &cashPack()
{
    static const QJsonObject pack = [] {
        Q_INIT_RESOURCE(cashdefaults);
        const PackRead read = PackReader::shipped(QStringLiteral(
            ":/qt/qml/TripPlanner/kit/data/cash_defaults/packs/2026.08.1.json"));
        if (!read.ok())
            return QJsonObject();
        return read.document.object();
    }();
    return pack;
}

const QJsonObject &vocabularyPack()
{
    static const QJsonObject pack = [] {
        Q_INIT_RESOURCE(vocabularypack);
        const PackRead read = PackReader::shipped(QStringLiteral(
            ":/qt/qml/TripPlanner/kit/data/vocabulary/packs/2026.09.1.json"));
        if (!read.ok())
            return QJsonObject();
        return read.document.object();
    }();
    return pack;
}

const QJsonObject &ratePack()
{
    static const QJsonObject pack = [] {
        Q_INIT_RESOURCE(currencyrates);
        const PackRead read = PackReader::shipped(QStringLiteral(
            ":/qt/qml/TripPlanner/kit/data/currency_rates/packs/2026.09.1.json"));
        if (!read.ok())
            return QJsonObject();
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

double lineAmount(const QJsonObject &line, int partySize, int portDays)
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

} // namespace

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

        QVariantMap plan;
        plan[QStringLiteral("currencyCode")] = it.key();
        plan[QStringLiteral("currencySymbol")] = data.symbol;
        plan[QStringLiteral("portNames")] = data.portNames;
        plan[QStringLiteral("estimatedAmount")] = estimated;
        plan[QStringLiteral("portDays")] = data.portDays;
        plan[QStringLiteral("breakdown")] = breakdown;
        m_plans.append(plan);
    }

    emit totalsChanged();
    emit plansChanged();
}

