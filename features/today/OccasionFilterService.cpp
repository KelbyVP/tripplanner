#include "OccasionFilterService.h"

OccasionCategory OccasionFilterService::categorize(const OccasionRow &occasion)
{
    if (occasion.critical) {
        return OccasionCategory::Deadline;
    }
    
    QString kind = occasion.kind.toLower();
    QString name = occasion.name.toLower();
    
    if (kind.contains(QLatin1String("dining")) || kind.contains(QLatin1String("meal")) || kind.contains(QLatin1String("dinner")) || kind.contains(QLatin1String("lunch")) || kind.contains(QLatin1String("breakfast")) ||
        name.contains(QLatin1String("dining")) || name.contains(QLatin1String("meal")) || name.contains(QLatin1String("dinner")) || name.contains(QLatin1String("lunch")) || name.contains(QLatin1String("breakfast"))) {
        return OccasionCategory::Dining;
    }
    
    if (kind.contains(QLatin1String("excursion")) || kind.contains(QLatin1String("tour")) ||
        name.contains(QLatin1String("excursion")) || name.contains(QLatin1String("tour"))) {
        return OccasionCategory::Excursion;
    }
    
    if (kind.contains(QLatin1String("entertainment")) || kind.contains(QLatin1String("show")) ||
        name.contains(QLatin1String("entertainment")) || name.contains(QLatin1String("show"))) {
        return OccasionCategory::Entertainment;
    }
    
    if (kind.contains(QLatin1String("port")) || kind.contains(QLatin1String("transit")) || kind.contains(QLatin1String("ashore")) || kind.contains(QLatin1String("embark")) || kind.contains(QLatin1String("disembark")) ||
        name.contains(QLatin1String("port")) || name.contains(QLatin1String("transit")) || name.contains(QLatin1String("ashore")) || name.contains(QLatin1String("embark")) || name.contains(QLatin1String("disembark"))) {
        return OccasionCategory::Port;
    }
    
    return OccasionCategory::All;
}

QList<OccasionRow> OccasionFilterService::filterOccasions(const QList<OccasionRow> &occasions, OccasionCategory category)
{
    if (category == OccasionCategory::All) {
        return occasions;
    }
    
    QList<OccasionRow> result;
    for (const auto &occ : occasions) {
        if (categorize(occ) == category) {
            result.append(occ);
        }
    }
    return result;
}

std::optional<OccasionRow> OccasionFilterService::nextOccasion(const QList<OccasionRow> &occasions, const QString &currentHhmm)
{
    for (const auto &occ : occasions) {
        if (occ.start > currentHhmm) {
            return occ;
        }
    }
    return std::nullopt;
}
