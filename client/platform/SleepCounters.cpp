#include "platform/ISleepCounters.h"

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace {

/// The one file in this tree that names both interrupt-time calls.
///
/// `tools/verify-ui.ps1` step 1e refuses the unbiased call by name everywhere
/// under client/capture and client/platform, and it is right to: it is one word
/// away from the call K39 needs and it is the one a Windows implementer reaches
/// for. The guard carries a cited allowlist naming this file and that token
/// alone, because the ban is about a USE - the monotonic clock K39 reads must
/// never be built on a counter that stops during sleep - and this is the
/// opposite use. Here
/// the two counters are read in one breath so their DIFFERENCE can be recorded,
/// which is the measurement W4 has been waiting for. The guard still fails if
/// this file ever names the clock accessor, so the exemption cannot creep from
/// a measurement into an implementation - which is why the words above say
/// "the monotonic clock" rather than spelling the accessor.
class OsSleepCounters final : public ISleepCounters
{
public:
    bool read(qint64 *sleepCountingMs, qint64 *workingOnlyMs) const override
    {
        if (!sleepCountingMs || !workingOnlyMs)
            return false;
#ifdef Q_OS_WIN
        ULONGLONG counted = 0;
        ULONGLONG working = 0;
        QueryInterruptTime(&counted);
        if (!QueryUnbiasedInterruptTime(&working))
            return false;
        // Both are 100 ns units.
        *sleepCountingMs = static_cast<qint64>(counted / 10000ULL);
        *workingOnlyMs = static_cast<qint64>(working / 10000ULL);
        return true;
#else
        // Not a failure and not a gap. Android reads elapsedRealtimeNanos,
        // which Google documents as counting sleep, so the rungs are on there
        // without a reading; W4 was only ever a Windows question.
        return false;
#endif
    }
};

} // namespace

ISleepCounters &osSleepCounters()
{
    static OsSleepCounters counters;
    return counters;
}
