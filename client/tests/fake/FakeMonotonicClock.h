#pragma once

#include "fake/FakePlatformServices.h"

/// Sleep-counting fake. sleepMs advances mono_ms, matching elapsedRealtime
/// / QueryInterruptTime. A sleep-stopping clock belongs only in tests that
/// prove the phantom jump, never on the production path.
class FakeMonotonicClock : public FakePlatformServices
{
public:
    explicit FakeMonotonicClock(
        QString id = QStringLiteral("11111111-2222-4333-8444-555555555555"))
        : FakePlatformServices(std::move(id))
    {
    }

    void sleepMs(qint64 ms) { setMonotonicMs(monotonicMs() + ms); }
};
