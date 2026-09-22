#include "LuggageBalanceCalculator.h"

namespace TripPlanner {

LuggageBalanceCalculator::LuggageBalanceCalculator(QObject *parent)
    : QObject(parent)
{
    // Initialize default bags for transatlantic cruise (23 kg checked, 10 kg carry-on)
    addBag(QStringLiteral("checked"), QStringLiteral("Checked Bag"), 23.0, 3.5);
    addBag(QStringLiteral("carryon"), QStringLiteral("Carry-on"), 10.0, 2.0);
}

LuggageBalanceCalculator *LuggageBalanceCalculator::create(QQmlEngine *engine, QJSEngine *)
{
    static LuggageBalanceCalculator *instance = nullptr;
    if (!instance) {
        instance = new LuggageBalanceCalculator(engine);
    }
    QQmlEngine::setObjectOwnership(instance, QQmlEngine::CppOwnership);
    return instance;
}

void LuggageBalanceCalculator::addBag(const QString &bagId, const QString &label, double limitKg, double tareWeightKg)
{
    Bag bag;
    bag.bagId = bagId;
    bag.label = label;
    bag.limitKg = limitKg;
    bag.tareWeightKg = tareWeightKg;
    m_bags.insert(bagId, bag);
    if (!m_contentsWeightKg.contains(bagId)) {
        m_contentsWeightKg.insert(bagId, 0.0);
    }
    emit weightsChanged();
}

void LuggageBalanceCalculator::addItemWeight(const QString &bagId, double itemWeightKg, int quantity)
{
    if (!m_bags.contains(bagId)) {
        return; // Bag not found
    }
    double current = m_contentsWeightKg.value(bagId, 0.0);
    current += (itemWeightKg * quantity);
    m_contentsWeightKg.insert(bagId, current);
    emit weightsChanged();
}

QString LuggageBalanceCalculator::bagLabel(const QString &bagId) const
{
    return m_bags.value(bagId).label;
}

double LuggageBalanceCalculator::totalWeightKg(const QString &bagId) const
{
    if (!m_bags.contains(bagId)) {
        return 0.0;
    }
    const Bag &bag = m_bags.value(bagId);
    double contentsWeight = m_contentsWeightKg.value(bagId, 0.0);
    return bag.tareWeightKg + contentsWeight;
}

bool LuggageBalanceCalculator::isOverweight(const QString &bagId) const
{
    if (!m_bags.contains(bagId)) {
        return false;
    }
    return totalWeightKg(bagId) > m_bags.value(bagId).limitKg;
}

double LuggageBalanceCalculator::remainingAllowanceKg(const QString &bagId) const
{
    if (!m_bags.contains(bagId)) {
        return 0.0;
    }
    double limit = m_bags.value(bagId).limitKg;
    double current = totalWeightKg(bagId);
    double remaining = limit - current;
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

} // namespace TripPlanner
