#include "OccasionFilterService.h"

#include "TimeDomain.h"

#include <array>
#include <cstddef>

namespace {

// First matching rule wins. Deadline is the critical flag, then dining, then
// excursion, then entertainment, then port. A later needle never overrides an
// earlier category, which is why "Dinner tour" stays dining.
struct CategoryRule {
    OccasionCategory category;
    bool onCritical;
    const char *needles[6];
};

constexpr CategoryRule kCategoryRules[] = {
    { OccasionCategory::Deadline, true, { nullptr } },
    { OccasionCategory::Dining, false, { "dining", "meal", "dinner", "lunch", "breakfast", nullptr } },
    { OccasionCategory::Excursion, false, { "excursion", "tour", nullptr } },
    { OccasionCategory::Entertainment, false, { "entertainment", "show", nullptr } },
    { OccasionCategory::Port, false, { "port", "transit", "ashore", "embark", "disembark", nullptr } },
};

struct CategoryName {
    OccasionCategory category;
    const char *name;
};

constexpr CategoryName kCategoryNames[] = {
    { OccasionCategory::All, "All" },
    { OccasionCategory::Port, "Port" },
    { OccasionCategory::Excursion, "Excursion" },
    { OccasionCategory::Dining, "Dining" },
    { OccasionCategory::Entertainment, "Entertainment" },
    { OccasionCategory::Deadline, "Deadline" },
};

constexpr std::array<OccasionCategory, 6> kChoiceOrder = {
    OccasionCategory::Deadline,
    OccasionCategory::Dining,
    OccasionCategory::Excursion,
    OccasionCategory::Entertainment,
    OccasionCategory::Port,
    OccasionCategory::All,
};
static_assert(kChoiceOrder.size() == 6);

} // namespace

OccasionCategory OccasionFilterService::categorize(const OccasionRow &occasion)
{
    const QString kind = occasion.kind.toLower();
    const QString name = occasion.name.toLower();
    for (const CategoryRule &rule : kCategoryRules) {
        if (rule.onCritical) {
            if (occasion.critical)
                return rule.category;
            continue;
        }
        for (const char *needle : rule.needles) {
            if (needle == nullptr)
                break;
            const QLatin1String token(needle);
            if (kind.contains(token) || name.contains(token))
                return rule.category;
        }
    }
    return OccasionCategory::All;
}

QString OccasionFilterService::categoryName(OccasionCategory category)
{
    for (const CategoryName &row : kCategoryNames) {
        if (row.category == category)
            return QString::fromLatin1(row.name);
    }
    return {};
}

OccasionCategory OccasionFilterService::categoryByName(const QString &name)
{
    for (const CategoryName &row : kCategoryNames) {
        if (name == QLatin1String(row.name))
            return row.category;
    }
    return OccasionCategory::All;
}

QStringList OccasionFilterService::categoryChoices(const QList<OccasionRow> &occasions)
{
    bool seen[6] = {};
    for (const OccasionRow &occasion : occasions) {
        const OccasionCategory category = categorize(occasion);
        for (std::size_t i = 0; i < kChoiceOrder.size(); ++i) {
            if (kChoiceOrder[i] == category)
                seen[i] = true;
        }
    }

    QStringList present;
    for (std::size_t i = 0; i < kChoiceOrder.size(); ++i) {
        if (seen[i])
            present.append(categoryName(kChoiceOrder[i]));
    }
    // One category has nothing to filter. Two or more need an All chip so the
    // diary can show every row again.
    if (present.size() > 1) {
        const QString all = categoryName(OccasionCategory::All);
        present.removeAll(all);
        present.prepend(all);
    }
    return present;
}

QList<OccasionRow> OccasionFilterService::filterOccasions(const QList<OccasionRow> &occasions,
                                                          OccasionCategory category)
{
    if (category == OccasionCategory::All)
        return occasions;

    QList<OccasionRow> result;
    for (const OccasionRow &occasion : occasions) {
        if (categorize(occasion) == category)
            result.append(occasion);
    }
    return result;
}

std::optional<OccasionRow> OccasionFilterService::nextOccasion(const QList<OccasionRow> &occasions,
                                                              const QString &currentHhmm)
{
    // Both clocks go through the ship parser. An unpadded "9:30" is not a
    // clock (Brief 05 K12), so string order must not decide the row.
    const int now = TimeDomain::parseShipHhmm(currentHhmm);
    if (now < 0)
        return std::nullopt;
    for (const OccasionRow &occasion : occasions) {
        const int start = TimeDomain::parseShipHhmm(occasion.start);
        if (start >= 0 && start > now)
            return occasion;
    }
    return std::nullopt;
}
