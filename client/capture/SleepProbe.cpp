#include "capture/SleepProbe.h"

#include "capture/ClockAnchor.h"
#include "store/DeviceSchema.h"

SleepProbe::SleepProbe(const QString &root, ISleepCounters &counters,
                       IPlatformServices &platform)
    : m_store(root)
    , m_counters(counters)
    , m_platform(platform)
{
}

QString SleepProbe::filePath() const
{
    return m_store.pathFor(DeviceSchema::sleepEvidence());
}

SleepEvidence SleepProbe::recorded() const
{
    const kvp::Result<QJsonObject> stored =
        m_store.records().get(DeviceSchema::sleepEvidence(), sleepEvidenceRowId());
    if (!stored.ok())
        return {};
    return sleepEvidenceFromRecord(stored.value());
}

SleepEvidence SleepProbe::sample(qint64 nowMs)
{
    const SleepEvidence kept = recorded();

    SleepEvidence fresh;
    qint64 counting = 0;
    qint64 working = 0;
    if (m_counters.read(&counting, &working)) {
        fresh.present = true;
        fresh.bootId = m_platform.bootId();
        fresh.sleepCountingMs = counting;
        fresh.workingOnlyMs = working;
        fresh.divergenceMs = counting - working;
        fresh.recordedAtMs = nowMs;
    }

    const SleepEvidence merged = mergeSleepEvidence(kept, fresh);
    // Only when the reading actually moved. Resuming a hundred times without
    // sleeping in between learns nothing, and rewriting the file each time
    // would put the app's foregrounding history where an observation belongs.
    const bool learnt =
        merged.present && (!kept.present || merged.divergenceMs > kept.divergenceMs);
    if (learnt)
        m_store.records().upsert(DeviceSchema::sleepEvidence(),
                                 sleepEvidenceRecord(merged));
    installSleepEvidence(merged);
    return merged;
}
