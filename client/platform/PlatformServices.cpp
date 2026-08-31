#include "platform/IPlatformServices.h"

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

class StubPlatformServices : public IPlatformServices
{
public:
    QString deviceId() const override { return kStubDeviceId; }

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
        static const QString id =
            QUuid::createUuid().toString(QUuid::WithoutBraces);
        return id;
    }
};

} // namespace

IPlatformServices *stubPlatformServices()
{
    static StubPlatformServices stub;
    return &stub;
}
