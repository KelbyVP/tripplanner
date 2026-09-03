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

/// The decision, persisted beside the Brief 15 index.json row. Device only,
/// never on the wire (K10). Absent means never screened, which is not clean.
struct ScreenVerdict {
    ScreenOutcome outcome{ScreenOutcome::HeldBack};
    bool classified{false};
    /// The worst category that fired, and the one the reason line names.
    std::optional<ScreenCategory> reason;
    /// Every category that fired, severity descending, deduped.
    QVector<ScreenCategory> categories;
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
