#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>

/// One port's shore-side minutes. `hit` is the whole contract: a caller that
/// reads walkMin without reading hit gets zeros, never another port's numbers
/// and never a plausible-looking default.
///
/// `basis` is the sentence naming the route the walk follows - the provider's
/// own words on a pipeline-produced pack, and empty on the placeholder. It is
/// provenance, never part of the arithmetic: a dropped entry hands back an
/// empty basis along with its zeros, so a sentence can never appear beside
/// minutes nobody stands behind.
struct WalkPackEntry
{
    bool hit{false};
    int walkMin{0};
    int taxiMin{0};
    QString portAgent;
    QString basis;
};

/// Brief 13 K11. The curated walk-minutes pack, as a pure value.
///
/// Pure by design, following AshoreWindow: no QObject, no Qt UI type, no
/// network, no clock. It reads JSON and answers questions about ports.
///
/// The MINUTES have no JS twin and no copy under data/*/packs/. What exists
/// server-side is walk_method_pack.js - the curated question, its bounds and
/// the trip-wide padding - which a hook does read; the per-port answers are
/// produced by the pipeline and land here as a manifest, so twinning them
/// would put a second writer on numbers that have exactly one.
class LeaveByWalkPack
{
public:
    /// Pure. Anything unreadable yields an empty pack rather than a throw: the
    /// leave-by is blank without a pack hit, which is the safe answer.
    static LeaveByWalkPack parse(const QByteArray &json);

    /// One QFile open. A path that does not exist, cannot be opened, or does
    /// not hold a pack yields an empty pack.
    static LeaveByWalkPack load(const QString &path);

    /// The shipped pack, parsed once from the qrc on first call. This is the
    /// one production entry point: a ViewModel may not open a file
    /// (tdd-01 6.4.7), and 29 test sites construct LeaveByViewModel directly
    /// rather than through create(), so a per-object load would leave most of
    /// the suite with an empty pack.
    static const LeaveByWalkPack &shipped();

    /// Exact key, the server's days.place_name verbatim. An unknown or empty
    /// name misses.
    WalkPackEntry lookup(const QString &portName) const;

    /// "placeholder" or "pipeline" - which half of the tree produced these
    /// minutes. Empty when the file makes no claim, or makes one that is not a
    /// string. The client does not gate on it (a leave-by does not depend on
    /// knowing where the minutes came from); client/tools/verify-ui.ps1 does,
    /// so a shipped pack claiming neither fails rather than passing as either.
    QString source() const { return m_source; }

    int contingencyWalkMin() const { return m_contingencyWalkMin; }
    int contingencyTaxiMin() const { return m_contingencyTaxiMin; }
    int defaultBufferMin() const { return m_defaultBufferMin; }

private:
    QHash<QString, WalkPackEntry> m_byPort;
    QString m_source;
    int m_contingencyWalkMin{0};
    int m_contingencyTaxiMin{0};
    int m_defaultBufferMin{0};
};
