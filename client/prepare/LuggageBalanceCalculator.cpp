#include "LuggageBalanceCalculator.h"
#include "QmlSingleton.h"

namespace TripPlanner {

LuggageBalanceCalculator::LuggageBalanceCalculator(QObject *parent)
    : QObject(parent)
{
    resetBagsToDefaults();
}

LuggageBalanceCalculator *LuggageBalanceCalculator::create(QQmlEngine *engine, QJSEngine *)
{
    return qmlSingleton<LuggageBalanceCalculator>(engine, [] {
        return new LuggageBalanceCalculator(nullptr);
    });
}

void LuggageBalanceCalculator::resetBagsToDefaults()
{
    m_bags.clear();
    m_contentsWeightKg.clear();
    m_recordedPackCheckedKg = 0.0;
    m_recordedPackCarryOnKg = 0.0;
    m_hasRecordedPackEstimate = false;
    addBag(QStringLiteral("checked"), QStringLiteral("Checked Bag"), 23.0, 3.5);
    addBag(QStringLiteral("carryon"), QStringLiteral("Carry-on"), 10.0, 2.0);
}

void LuggageBalanceCalculator::addBag(const QString &bagId, const QString &label, double limitKg, double tareWeightKg)
{
    Bag bag;
    bag.bagId = bagId;
    bag.label = label;
    bag.limitKg = limitKg;
    bag.tareWeightKg = tareWeightKg;
    m_bags.insert(bagId, bag);
    if (!m_contentsWeightKg.contains(bagId))
        m_contentsWeightKg.insert(bagId, 0.0);
    emit weightsChanged();
}

void LuggageBalanceCalculator::addItemWeight(const QString &bagId, double itemWeightKg, int quantity)
{
    if (!m_bags.contains(bagId))
        return;
    double current = m_contentsWeightKg.value(bagId, 0.0);
    current += (itemWeightKg * quantity);
    m_contentsWeightKg.insert(bagId, qMax(0.0, current));
    emit weightsChanged();
}

void LuggageBalanceCalculator::setContentsWeightKg(const QString &bagId, double contentsKg)
{
    if (!m_bags.contains(bagId))
        return;
    const double clamped = qMax(0.0, contentsKg);
    if (qFuzzyCompare(m_contentsWeightKg.value(bagId, 0.0) + 1.0, clamped + 1.0))
        return;
    m_contentsWeightKg.insert(bagId, clamped);
    emit weightsChanged();
}

void LuggageBalanceCalculator::setBagLimitKg(const QString &bagId, double limitKg)
{
    if (!m_bags.contains(bagId))
        return;
    const double clamped = qBound(1.0, limitKg, 100.0);
    Bag &bag = m_bags[bagId];
    if (qFuzzyCompare(bag.limitKg, clamped))
        return;
    bag.limitKg = clamped;
    emit weightsChanged();
}

void LuggageBalanceCalculator::setCheckedLimitKg(double limitKg)
{
    setBagLimitKg(QStringLiteral("checked"), limitKg);
}

void LuggageBalanceCalculator::setCarryOnLimitKg(double limitKg)
{
    setBagLimitKg(QStringLiteral("carryon"), limitKg);
}

QString LuggageBalanceCalculator::bagLabel(const QString &bagId) const
{
    return m_bags.value(bagId).label;
}

double LuggageBalanceCalculator::totalWeightKg(const QString &bagId) const
{
    if (!m_bags.contains(bagId))
        return 0.0;
    const Bag &bag = m_bags.value(bagId);
    const double contentsWeight = m_contentsWeightKg.value(bagId, 0.0);
    return bag.tareWeightKg + contentsWeight;
}

bool LuggageBalanceCalculator::isOverweight(const QString &bagId) const
{
    if (!m_bags.contains(bagId))
        return false;
    return totalWeightKg(bagId) > m_bags.value(bagId).limitKg;
}

double LuggageBalanceCalculator::remainingAllowanceKg(const QString &bagId) const
{
    if (!m_bags.contains(bagId))
        return 0.0;
    const double limit = m_bags.value(bagId).limitKg;
    const double current = totalWeightKg(bagId);
    const double remaining = limit - current;
    return remaining > 0.0 ? remaining : 0.0;
}

double LuggageBalanceCalculator::kgToLbs(double kg)
{
    return kg * 2.20462;
}

double LuggageBalanceCalculator::lbsToKg(double lbs)
{
    return lbs / 2.20462;
}

double LuggageBalanceCalculator::estimateItemWeightKg(const QString &category, double explicitWeightKg)
{
    if (explicitWeightKg > 0.0)
        return explicitWeightKg;
    const QString c = category.trimmed().toLower();
    if (c == QLatin1String("shoes") || c == QLatin1String("footwear"))
        return 0.85;
    if (c == QLatin1String("formal") || c == QLatin1String("suit") || c == QLatin1String("gown"))
        return 0.80;
    if (c == QLatin1String("outerwear") || c == QLatin1String("jacket") || c == QLatin1String("coat"))
        return 0.65;
    if (c == QLatin1String("bottoms") || c == QLatin1String("bottom") || c == QLatin1String("pants"))
        return 0.45;
    if (c == QLatin1String("attire") || c == QLatin1String("dress"))
        return 0.40;
    if (c == QLatin1String("tops") || c == QLatin1String("top") || c == QLatin1String("shirt"))
        return 0.25;
    if (c == QLatin1String("electronics") || c == QLatin1String("health"))
        return 0.25;
    return 0.30;
}

bool LuggageBalanceCalculator::isCarryOnCategory(const QString &category)
{
    const QString c = category.trimmed().toLower();
    return c == QLatin1String("essential")
        || c == QLatin1String("health")
        || c == QLatin1String("electronics")
        || c == QLatin1String("documents");
}

void LuggageBalanceCalculator::recordPackEstimateKg(double checkedContentsKg, double carryOnContentsKg)
{
    m_recordedPackCheckedKg = qMax(0.0, checkedContentsKg);
    m_recordedPackCarryOnKg = qMax(0.0, carryOnContentsKg);
    m_hasRecordedPackEstimate = true;
}

} // namespace TripPlanner
