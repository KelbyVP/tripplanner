#pragma once

#include "IPlatformServices.h"

/// Injected device id. Other grants stay at the unset default.
class FakePlatformServices : public IPlatformServices
{
public:
    QString id = QStringLiteral("fake-device-id");
    qint64 monoMs{0};
    QString boot;

    QString deviceId() const override { return id; }
    bool registerDevice(const QString &) override { return false; }
    NotificationPermission permission() const override
    {
        return NotificationPermission::NotAsked;
    }
    void requestPermission() override {}
    bool scheduleAlarm(AlarmId, QDateTime, QString) override { return false; }
    bool cancelAlarm(AlarmId) override { return false; }
    bool alarmsConfirmed(AlarmId) const override { return false; }
    MicrophonePermission micPermission() const override
    {
        return MicrophonePermission::NotAsked;
    }
    void requestMicPermission() override {}
    Metered metered() const override { return Metered::Unknown; }
    qint64 monotonicElapsedMs() const override { return monoMs; }
    QString bootId() const override { return boot; }
};
