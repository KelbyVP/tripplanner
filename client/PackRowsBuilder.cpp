#include "PackRowsBuilder.h"

#include "TravelerId.h"
#include "prepare/LuggageBalanceCalculator.h"
#include "ui/Formats.h"

#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>

namespace {

QJsonObject selectedPlan(const QJsonArray &plans, const QString &travelerId)
{
    for (const QJsonValue &value : plans) {
        const QJsonObject plan = value.toObject();
        if (travelerIdOf(plan) == travelerId && !travelerId.isEmpty())
            return plan;
    }
    if (plans.isEmpty())
        return {};
    return plans.at(0).toObject();
}

} // namespace

namespace PackRowsBuilder {

PackRows build(const QJsonArray &plans, const QJsonObject &states, const QString &travelerId)
{
    PackRows out;
    const QJsonObject plan = selectedPlan(plans, travelerId);
    out.travelerLabel = displayNameOf(plan);
    out.hasOtherTraveler = plans.size() > 1;

    const QJsonArray rawLines = plan.value(QStringLiteral("lines")).toArray();
    for (const QJsonValue &value : rawLines) {
        const QJsonObject line = value.toObject();
        const QString decision = line.value(QStringLiteral("decision")).toString();
        if (!decision.isEmpty() && decision != QLatin1String("include"))
            continue;
        PackLineView row;
        row.itemId = line.value(QStringLiteral("item_id")).toString();
        row.name = line.value(QStringLiteral("name")).toString();
        row.category = line.value(QStringLiteral("category")).toString();
        const QString state = states.value(row.itemId).toString();
        row.worn = state == QLatin1String("worn");
        row.packed = row.worn || state == QLatin1String("packed");
        row.coverCount = line.value(QStringLiteral("covers_occasion_ids")).toArray().size();
        row.weightKg = TripPlanner::LuggageBalanceCalculator::estimateItemWeightKg(
            row.category, line.value(QStringLiteral("weight_kg")).toDouble(0.0));
        row.reason = line.value(QStringLiteral("reason")).toString().trimmed();
        const auto why = Formats::splitReason(row.reason);
        row.whyLead = why.first;
        row.whyRest = why.second;
        out.lines.append(row);
    }
    std::sort(out.lines.begin(), out.lines.end(), [](const PackLineView &a, const PackLineView &b) {
        if (a.category != b.category)
            return a.category < b.category;
        if (a.name != b.name)
            return a.name < b.name;
        return a.itemId < b.itemId;
    });

    const QJsonArray rawLeave = plan.value(QStringLiteral("leave_out")).toArray();
    for (const QJsonValue &value : rawLeave) {
        const QJsonObject row = value.toObject();
        PackLeaveView leave;
        leave.name = row.value(QStringLiteral("name")).toString();
        leave.reason = row.value(QStringLiteral("reason")).toString().trimmed();
        const auto why = Formats::splitReason(leave.reason);
        leave.whyLead = why.first;
        leave.whyRest = why.second;
        out.leave.append(leave);
    }

    const QJsonArray rawGaps = plan.value(QStringLiteral("gaps")).toArray();
    for (const QJsonValue &value : rawGaps) {
        PackGapView gap;
        gap.reason = value.toObject().value(QStringLiteral("reason")).toString().trimmed();
        const auto why = Formats::splitReason(gap.reason);
        gap.whyLead = why.first;
        gap.whyRest = why.second;
        out.gaps.append(gap);
    }

    if (plans.isEmpty())
        out.emptyKind = QStringLiteral("plan");
    else if (out.lines.isEmpty() && out.gaps.isEmpty())
        out.emptyKind = QStringLiteral("items");
    return out;
}

} // namespace PackRowsBuilder
