#pragma once

#include <QtGlobal>

/// Brief 15 W4. The two OS counters whose difference IS accumulated sleep.
///
/// Windows keeps two interrupt-time counters. One counts every tick since boot,
/// sleep and hibernation included; the other counts only the time the machine
/// spent in the working state. Subtract the second from the first and what is
/// left is how long this machine has slept since it booted.
///
/// That subtraction is the whole of W4. The brief asked whether the counter
/// K39 reads keeps running across a suspend, and no amount of documentation
/// answers it for a given machine - only a reading does. A machine that has
/// never slept returns two numbers that agree, which is a null rather than a
/// pass, and it is why the question stayed open through Brief 15: the answer
/// needs a machine that has slept, and no lab step will reliably be run.
///
/// So the app takes the reading itself. `SleepProbe` samples this seam at
/// startup and on every resume and records what it saw; `clockJumpRungsAvailable()`
/// answers from the recording.
///
/// The seam exists so a test needs no sleep. The one real implementation is
/// Windows-only and lives in `SleepCounters.cpp`; every other platform answers
/// false, because Android's `elapsedRealtimeNanos` is documented to count sleep
/// and was never the thing in doubt.
///
/// This is NOT `IPlatformServices`. That seam answers "what time is it on the
/// monotonic clock" and its answer feeds every anchor; this one answers "has
/// this machine ever slept" and its answer feeds one gate. Folding the second
/// into the first would put a measurement about the clock inside the clock.
class ISleepCounters
{
public:
    virtual ~ISleepCounters() = default;

    /// Both counters in milliseconds since boot, sampled one after the other.
    ///
    /// `sleepCountingMs` keeps running while the machine sleeps.
    /// `workingOnlyMs` stops. Neither is the clock `monotonicMs()` returns;
    /// this call exists to compare them, never to be one of them.
    ///
    /// True on a platform that answers, with both outputs filled. False leaves
    /// both untouched, and a null pointer is a false.
    virtual bool read(qint64 *sleepCountingMs, qint64 *workingOnlyMs) const = 0;
};

/// The OS reader. Same pointer every call, no file, no state.
ISleepCounters &osSleepCounters();
