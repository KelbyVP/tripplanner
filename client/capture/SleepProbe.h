#pragma once

#include "capture/SleepEvidence.h"
#include "platform/IPlatformServices.h"
#include "platform/ISleepCounters.h"
#include "store/DeviceStore.h"

#include <QString>

/// Brief 15 W4, the taking of the reading.
///
/// Samples both interrupt-time counters, merges what it read with what this
/// device already recorded, persists the survivor, and installs it as the
/// answer `clockJumpRungsAvailable()` gives for the rest of the process.
///
/// It is sampled at startup and again whenever the application becomes active,
/// which is the portable shape of "on resume". It does not need to catch the
/// resume INSTANT: the divergence it reads is cumulative since boot, so a
/// sample taken minutes - or launches - after a suspend reads the same number.
/// That is why there is no native power-event filter here; one would add a
/// platform seam and buy nothing.
///
/// The write is `DeviceStore`'s, so it is the same tmp-then-rename every other
/// durable store on this device uses, and an EMPTY ROOT writes nothing at all
/// rather than dropping a file beside the working directory.
class SleepProbe
{
public:
    /// Tests pass a temp path. Production passes AppDataLocation + "/clocks".
    /// Neither the counters nor the platform services are owned; both must
    /// outlive this.
    SleepProbe(const QString &root, ISleepCounters &counters,
               IPlatformServices &platform);

    SleepProbe(const SleepProbe &) = delete;
    SleepProbe &operator=(const SleepProbe &) = delete;

    /// `<root>/sleep_evidence.json`, absolute. Empty for an empty root.
    QString filePath() const;

    /// What is on disk. Absent on an empty root, a missing record, a store
    /// that refuses, and a record that does not read back whole.
    SleepEvidence recorded() const;

    /// Reads both counters, merges with `recorded()`, persists the survivor if
    /// it differs from what was stored, and installs it. Returns the record now
    /// in force.
    ///
    /// A platform whose counters do not answer changes nothing: the stored
    /// record is installed as it stands, so a build on a platform with no
    /// reading never loses one it already had.
    ///
    /// The install happens whether or not the write landed. The reading is the
    /// fact; persistence is only what carries it past a restart, and a store
    /// that refused is not a reason to disbelieve the counters.
    SleepEvidence sample(qint64 nowMs);

private:
    DeviceStore m_store;
    ISleepCounters &m_counters;
    IPlatformServices &m_platform;
};
