#include "platform/IPlatformServices.h"

#include <kvp/core/deviceid.h>

#include <QFile>
#include <QUuid>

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
#ifdef Q_OS_ANDROID
#include <QJniObject>
#endif

namespace {

const QString kStubDeviceId =
    QStringLiteral("8f3c0a1e-4b2d-4c1a-9e0f-7a6b5c4d3e2f");

/// The application folder core-kernel persists the device id under. Not the
/// capture root: the id has to be readable before any trip state opens.
const QString kAppFolder = QStringLiteral("TripPlanner");

/// Everything the OS answers. The stub and the production services differ in
/// deviceId() and in nothing else, so the two Windows/Android bodies below are
/// written once.
class OsPlatformServices : public IPlatformServices
{
public:
    qint64 monotonicMs() const override
    {
#ifdef Q_OS_WIN
        ULONGLONG interruptTime = 0;
        QueryInterruptTime(&interruptTime);
        return static_cast<qint64>(interruptTime / 10000ULL);
#elif defined(Q_OS_ANDROID)
        const jlong ns = QJniObject::callStaticMethod<jlong>(
            "android/os/SystemClock", "elapsedRealtimeNanos", "()J");
        return static_cast<qint64>(ns / 1000000);
#else
        return 0;
#endif
    }

    QString bootId() const override
    {
#ifdef Q_OS_WIN
        struct BootEnv {
            GUID BootIdentifier;
            ULONG FirmwareType;
            ULONGLONG BootFlags;
        };
        using NtQuery = LONG(WINAPI *)(ULONG, void *, ULONG, ULONG *);
        auto ntq = reinterpret_cast<NtQuery>(GetProcAddress(
            GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation"));
        if (!ntq)
            return bootIdFromOsQuery(false, QUuid());
        BootEnv info{};
        ULONG got = 0;
        const LONG st = ntq(90, &info, sizeof(info), &got);
        return bootIdFromOsQuery(st >= 0, QUuid(info.BootIdentifier));
#elif defined(Q_OS_ANDROID)
        QFile f(QStringLiteral("/proc/sys/kernel/random/boot_id"));
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            const QString id = QString::fromUtf8(f.readAll()).trimmed();
            if (!id.isEmpty())
                return id;
        }
        return bootIdFromOsQuery(false, QUuid());
#else
        return bootIdFromOsQuery(false, QUuid());
#endif
    }
};

/// Test identity: a compile-time constant, so a fixture can compare against it.
class StubPlatformServices final : public OsPlatformServices
{
public:
    QString deviceId() const override { return kStubDeviceId; }
};

/// Production identity: minted once per install and persisted by core-kernel.
class RealPlatformServices final : public OsPlatformServices
{
public:
    QString deviceId() const override { return kvp::DeviceId(kAppFolder); }
};

} // namespace

IPlatformServices *stubPlatformServices()
{
    static StubPlatformServices stub;
    return &stub;
}

IPlatformServices *platformServices()
{
    static RealPlatformServices real;
    return &real;
}

QString bootIdFromOsQuery(bool ok, const QUuid &id)
{
    if (ok && !id.isNull())
        return id.toString(QUuid::WithoutBraces);
    static const QString fallback =
        QUuid::createUuid().toString(QUuid::WithoutBraces);
    return fallback;
}
