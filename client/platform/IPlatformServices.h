#pragma once

#include <QString>

/// TDD 01 6.4.6, Brief 15 K21. Device identity lives here so capture cannot
/// mint a rival id. PR 1 declares deviceId only: registerDevice, alarms, mic,
/// and metered have no caller yet, and an unused stub is the C46 shape.
class IPlatformServices
{
public:
    virtual ~IPlatformServices() = default;
    virtual QString deviceId() const = 0;
};

/// Compile-time constant UUID. Same pointer and same id every call; no file.
IPlatformServices *stubPlatformServices();
