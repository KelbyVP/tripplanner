#pragma once

#include <QByteArray>
#include <QHash>
#include <QString>

/// One port's curated shore-side minutes. `hit` is the whole contract: a caller
/// that reads walkMin without reading hit gets zeros, never another port's
/// numbers and never a plausible-looking default.
struct WalkPackEntry
{
    bool hit{false};
    int walkMin{0};
    int taxiMin{0};
    QString portAgent;
};

/// Brief 13 K11. The curated walk-minutes pack, as a pure value.
///
/// Pure by design, following AshoreWindow: no QObject, no Qt UI type, no
/// network, no clock. It reads JSON and answers questions about ports.
///
/// There is no JS twin under pb/pb_hooks and no copy under data/*/packs/. A
/// *_pack.js exists so a server-side hook can require() it, and no hook reads
/// walk minutes; a twin would have a reader on neither side.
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

    /// Exact key, the server's days.port_name verbatim. An unknown or empty
    /// name misses.
    WalkPackEntry lookup(const QString &portName) const;

    int contingencyWalkMin() const { return m_contingencyWalkMin; }
    int contingencyTaxiMin() const { return m_contingencyTaxiMin; }
    int defaultBufferMin() const { return m_defaultBufferMin; }

private:
    QHash<QString, WalkPackEntry> m_byPort;
    int m_contingencyWalkMin{0};
    int m_contingencyTaxiMin{0};
    int m_defaultBufferMin{0};
};
