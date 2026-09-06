#pragma once

#include <QString>
#include <QtGlobal>
#include <QUuid>

/// TDD 01 6.4.6, Brief 15 K21 / K39. Device identity lives here so capture
/// cannot mint a rival id. monotonicMs counts sleep: elapsedRealtimeNanos on
/// Android, QueryInterruptTime on Windows.
///
/// The trap is QueryUnbiasedInterruptTime, one word away. "Unbiased" names the
/// bias exactly: Microsoft documents that call as counting "only time that the
/// system is in the working state - therefore, the interrupt-time count is not
/// 'biased' by time the system spends in sleep or hibernation"
/// (learn.microsoft.com, windows/win32/sysinfo/interrupt-time; no link here,
/// because the client tree refuses a URL scheme outside host/).
/// K39 needs the biased counter, so the plain QueryInterruptTime is correct and
/// the unbiased pair is refused. QElapsedTimer and uptimeMillis stop during
/// sleep. GetTickCount64 does not stop on Windows - the same page says "To
/// retrieve elapsed time that accounts for sleep or hibernation, use the
/// GetTickCount or GetTickCount64 function" - it is refused for resolution and
/// for one named call per platform, not because it stalls.
///
/// W4 closed on 2026-09-06: see design-brief-15-capture section 9, "W4, as
/// closed". The documented direction was settled on 2026-09-03; the
/// discriminating measurement is now taken by the app itself - SleepProbe reads
/// both counters at startup and on every resume and records their difference -
/// and clockJumpRungsAvailable() answers from that recording. On a machine that
/// has not slept it still answers false, which is what this desktop shows.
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
/// This is the TEST identity. It was the production one until TDD 01 Phase 5
/// step 5.0, which meant every install stamped the same device id on every
/// capture row, clock anchor and check-in - one device, as far as any tie-break
/// could tell, for all of them. Production takes platformServices().
IPlatformServices *stubPlatformServices();

/// The production identity. Same pointer every call; the id is minted once per
/// install and persisted by core-kernel (K21: one device id, and it is this
/// one). Differs from the stub in deviceId() alone.
IPlatformServices *platformServices();

/// OS boot query: success returns the GUID; failure reuses one minted id
/// for the process (not a zero GUID, not android-boot).
QString bootIdFromOsQuery(bool ok, const QUuid &id);
