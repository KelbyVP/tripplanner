#pragma once

#include "TripData.h"
#include <QList>
#include <optional>
#include <QString>

using OccasionRow = Occasion;

enum class OccasionCategory {
    All,
    Port,
    Excursion,
    Dining,
    Entertainment,
    Deadline
};

class OccasionFilterService
{
public:
    static OccasionCategory categorize(const OccasionRow &occasion);
    static QList<OccasionRow> filterOccasions(const QList<OccasionRow> &occasions, OccasionCategory category);
    static std::optional<OccasionRow> nextOccasion(const QList<OccasionRow> &occasions, const QString &currentHhmm);
};
