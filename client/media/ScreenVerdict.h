#pragma once

#include <QString>
#include <QVector>

#include <optional>

/// Brief 19 K5. The seven categories product-spec 10.7 names, declared worst
/// first: the ordinal IS the severity rank, so the list and the order cannot
/// fall out of step. Worst first, by the cost of the mistake - a nude or an
/// intimate scene cannot be unseen, a credential can be used, a medical detail
/// is private, another family's child is not ours to publish, and the last two
/// are taste rather than harm.
enum class ScreenCategory {
    Nudity,
    IntimateContext,
    Document,
    Medical,
    OtherChildren,
    Screenshot,
    Unflattering,
};

constexpr int kScreenCategoryCount = 7;

/// Brief 19 K3. HeldBack is zero so a zeroed or forgotten verdict holds back.
/// A default that failed open would be the one defect nobody can walk back.
enum class ScreenOutcome {
    HeldBack = 0,
    Proposed = 1,
};

/// What a backend managed to say. CannotClassify is zero for the same reason.
enum class ScreenReadingState {
    CannotClassify = 0,
    Classified = 1,
};

/// One category a backend saw in one item.
struct ScreenFinding {
    /// Defaulted to the worst category, so an uninitialised finding is never
    /// the harmless one.
    ScreenCategory category{ScreenCategory::Nudity};
    float confidence{0};
};

/// One backend's answer for one item. It reports; it never decides.
/// ScreeningService owns severity and worst-wins (K5).
struct ScreenReading {
    ScreenReadingState state{ScreenReadingState::CannotClassify};
    QVector<ScreenFinding> findings;
};

/// Brief 19 PR 6. Which classifier took a decision, in three parts: the model's
/// own id, the sha256 of the weights, and the version of the prompt table it was
/// scored against. All three, because all three can move independently and any
/// one of them moving changes what the app would say about the same photograph.
///
/// It is the invalidation key for a stored verdict, and it is why PR 5 refused
/// to store one at all: a cached decision with nothing to compare against can
/// only go stale into a pass, and a pass is the one direction that cannot be
/// walked back.
///
/// Incomplete is the default, and an incomplete key is never equal to anything,
/// never trusted and never written.
struct ScreenModelKey {
    QString modelId;
    QString modelSha256;
    QString promptsVersion;

    /// All three parts present. A backend with no model answers false here.
    bool isComplete() const;
    /// Exact, part for part. Two incomplete keys are NOT equal: an empty key
    /// means "nobody knows", and two unknowns are not a match.
    bool operator==(const ScreenModelKey &other) const;
    bool operator!=(const ScreenModelKey &other) const { return !(*this == other); }
};

/// The decision, persisted beside the Brief 15 index.json row. Device only,
/// never on the wire (K10). Absent means never screened, which is not clean.
struct ScreenVerdict {
    ScreenOutcome outcome{ScreenOutcome::HeldBack};
    bool classified{false};
    /// The worst category that fired, and the one the reason line names.
    std::optional<ScreenCategory> reason;
    /// Every category that fired, severity descending, deduped.
    QVector<ScreenCategory> categories;
    /// The classifier that took this decision. Empty on a verdict taken with no
    /// model, which is exactly the verdict nobody may cache.
    ScreenModelKey model;
};

/// Higher is worse. A strict total order over the seven, so worst-wins has
/// exactly one answer for any set of findings.
int screenSeverity(ScreenCategory category);

/// Sort the categories worst first and name the worst as the reason. The one
/// home for that rule, so a verdict read off disk and a verdict just computed
/// cannot disagree.
void screenApplyWorstWins(ScreenVerdict &verdict);

/// Persistence tokens for index.json. Stable on disk and not UI copy - the
/// reason line the traveler reads belongs to the gallery (PR 5).
QString screenCategoryToken(ScreenCategory category);
std::optional<ScreenCategory> screenCategoryFromToken(const QString &token);
QString screenOutcomeToken(ScreenOutcome outcome);
/// Only the exact "proposed" token reads as clean. A newer build's token, a
/// truncation or a hand edit all hold back (K3).
ScreenOutcome screenOutcomeFromToken(const QString &token);
