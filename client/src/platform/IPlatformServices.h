#pragma once

#include <QDateTime>
#include <QString>

enum class NotificationPermission { Granted, Denied, NotAsked };
enum class MicrophonePermission { Granted, Denied, NotAsked };
enum class Metered { Yes, No, Unknown };

using AlarmId = QString;

/// Device identity and platform grants. deviceId() is the one identity.
class IPlatformServices
{
public:
    virtual ~IPlatformServices() = default;

    virtual QString deviceId() const = 0;
    virtual bool registerDevice(const QString &token) = 0;
    virtual NotificationPermission permission() const = 0;
    virtual void requestPermission() = 0;
    virtual bool scheduleAlarm(AlarmId id, QDateTime shipUtc, QString body) = 0;
    virtual bool cancelAlarm(AlarmId id) = 0;
    virtual bool alarmsConfirmed(AlarmId id) const = 0;
    virtual MicrophonePermission micPermission() const = 0;
    virtual void requestMicPermission() = 0;
    virtual Metered metered() const = 0;
    /// Must count sleep. Sleep-stopping clocks invent an overnight jump.
    virtual qint64 monotonicElapsedMs() const = 0;
    /// Changes on reboot. Stable across app restarts inside one boot.
    virtual QString bootId() const = 0;
};
