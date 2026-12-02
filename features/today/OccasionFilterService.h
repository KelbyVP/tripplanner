#pragma once

#include "TripData.h"

#include <QList>
#include <QString>
#include <QStringList>

#include <optional>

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
    static QString categoryName(OccasionCategory category);
    static OccasionCategory categoryByName(const QString &name);
    static QStringList categoryChoices(const QList<OccasionRow> &occasions);
    static QList<OccasionRow> filterOccasions(const QList<OccasionRow> &occasions,
                                              OccasionCategory category);
    static std::optional<OccasionRow> nextOccasion(const QList<OccasionRow> &occasions,
                                                   const QString &currentHhmm);
};
