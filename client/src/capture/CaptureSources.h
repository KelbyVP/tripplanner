#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QString>

/// One sensor seam for voice, photo, and video.
class MediaSource
{
public:
    virtual ~MediaSource() = default;
    virtual bool micGranted() const = 0;
    virtual bool cameraGranted() const = 0;
    virtual double level() const = 0;
    virtual bool start(const QString &kind) = 0;
    virtual QByteArray stop() = 0;
    virtual QByteArray takePhoto() = 0;
    virtual qint64 durationMs() const = 0;
    virtual QByteArray posterJpeg() const = 0;
};

/// Wall and UTC now. Tests inject a frozen clock.
class ClockSource
{
public:
    virtual ~ClockSource() = default;
    virtual QDateTime utcNow() const = 0;
    virtual QDateTime wallNow() const = 0;
};

struct LocationFix {
    bool valid{false};
    double lat{0.0};
    double lon{0.0};
    double accuracyM{0.0};
    int ageS{0};
    qint64 timestampMs{0};
};

/// Optional. A denied or stale fix omits coords.
class LocationSource
{
public:
    virtual ~LocationSource() = default;
    virtual LocationFix current() const = 0;
};

/// Free and used bytes on the capture volume.
class StorageSource
{
public:
    virtual ~StorageSource() = default;
    virtual qint64 freeBytes() const = 0;
    virtual qint64 usedBytes() const = 0;
};
