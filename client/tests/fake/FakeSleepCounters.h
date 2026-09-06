#pragma once

#include "platform/ISleepCounters.h"

/// Two counters a test sets by hand, so proving the W4 rule needs no suspend.
class FakeSleepCounters final : public ISleepCounters
{
public:
    void setAnswers(bool answers) { m_answers = answers; }
    /// Sets the pair from a working-state reading and the sleep on top of it,
    /// which is how a test says what it means: "this machine ran four hours and
    /// slept eight of them".
    void setReading(qint64 workingOnlyMs, qint64 sleptMs)
    {
        m_working = workingOnlyMs;
        m_counting = workingOnlyMs + sleptMs;
    }
    int reads() const { return m_reads; }

    bool read(qint64 *sleepCountingMs, qint64 *workingOnlyMs) const override
    {
        ++m_reads;
        if (!m_answers || !sleepCountingMs || !workingOnlyMs)
            return false;
        *sleepCountingMs = m_counting;
        *workingOnlyMs = m_working;
        return true;
    }

private:
    bool m_answers{true};
    qint64 m_counting{0};
    qint64 m_working{0};
    mutable int m_reads{0};
};
