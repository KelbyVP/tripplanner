#include "screening/ScreenVerdict.h"

#include <algorithm>
#include <cstddef>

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

static_assert(std::size(kCategoryTokens) == kScreenCategoryCount);

} // namespace

bool ScreenModelKey::isComplete() const
{
    return !modelId.isEmpty() && !modelSha256.isEmpty() && !promptsVersion.isEmpty();
}

bool ScreenModelKey::operator==(const ScreenModelKey &other) const
{
    // Completeness is part of the comparison on purpose. Two rows that both say
    // "I do not know which model judged me" are not a match, and treating them
    // as one would let an unkeyed verdict be reused by an unkeyed backend - the
    // exact fail-open path the key exists to close.
    if (!isComplete() || !other.isComplete())
        return false;
    return modelId == other.modelId && modelSha256 == other.modelSha256
        && promptsVersion == other.promptsVersion;
}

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
