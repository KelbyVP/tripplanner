#include "screening/ScreenVerdict.h"

#include <algorithm>

namespace {

// Index order matches ScreenCategory, which is declared worst first.
const char *const kCategoryTokens[kScreenCategoryCount] = {
    "nudity",
    "intimate_context",
    "document",
    "medical",
    "other_children",
    "screenshot",
    "unflattering",
};

} // namespace

int screenSeverity(ScreenCategory category)
{
    // The enum is declared worst first, so the rank is the ordinal read
    // backwards. Deriving it leaves no second table to drift from the first.
    return kScreenCategoryCount - 1 - static_cast<int>(category);
}

void screenApplyWorstWins(ScreenVerdict &verdict)
{
    std::sort(verdict.categories.begin(), verdict.categories.end(),
              [](ScreenCategory a, ScreenCategory b) {
                  return screenSeverity(a) > screenSeverity(b);
              });
    verdict.reason.reset();
    if (!verdict.categories.isEmpty())
        verdict.reason = verdict.categories.first();
}

QString screenCategoryToken(ScreenCategory category)
{
    return QString::fromLatin1(kCategoryTokens[static_cast<int>(category)]);
}

std::optional<ScreenCategory> screenCategoryFromToken(const QString &token)
{
    for (int i = 0; i < kScreenCategoryCount; ++i) {
        if (token == QLatin1String(kCategoryTokens[i]))
            return static_cast<ScreenCategory>(i);
    }
    return std::nullopt;
}

QString screenOutcomeToken(ScreenOutcome outcome)
{
    return outcome == ScreenOutcome::Proposed ? QStringLiteral("proposed")
                                              : QStringLiteral("held_back");
}

ScreenOutcome screenOutcomeFromToken(const QString &token)
{
    return token == QLatin1String("proposed") ? ScreenOutcome::Proposed
                                              : ScreenOutcome::HeldBack;
}
