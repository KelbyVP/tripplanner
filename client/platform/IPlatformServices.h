#pragma once

#include <QString>
#include <QtGlobal>
#include <QUuid>

/// TDD 01 6.4.6, Brief 15 K21 / K39. Device identity lives here so capture
/// cannot mint a rival id. monotonicMs counts sleep: elapsedRealtimeNanos
/// on Android, QueryInterruptTime on Windows. QElapsedTimer, uptimeMillis,
/// and GetTickCount64 stop during sleep and are forbidden for this reading.
class IPlatformServices
{
public:
    virtual ~IPlatformServices() = default;
    virtual QString deviceId() const = 0;
    virtual qint64 monotonicMs() const = 0;
    /// OS boot session, not a process UUID. Changes on reboot, survives
    /// process death on the same boot (Windows BootIdentifier / Android boot_id).
    virtual QString bootId() const = 0;
};

/// Compile-time constant UUID. Same pointer and same id every call; no file.
IPlatformServices *stubPlatformServices();

/// OS boot query: success returns the GUID; failure is a fresh id so a
/// failed lookup never aliases another boot (not a zero GUID, not a constant).
QString bootIdFromOsQuery(bool ok, const QUuid &id);
