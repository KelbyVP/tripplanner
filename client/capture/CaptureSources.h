#pragma once

#include "capture/CaptureIndex.h"

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QObject>
#include <QString>
#include <QTime>
#include <QTimeZone>

#include <optional>

/// Brief 15 sensor / clock / location / storage seams.

enum class MediaKind { Voice, Photo, Video };

class MediaSource
{
public:
    virtual ~MediaSource() = default;
    virtual bool permitted(MediaKind kind) const = 0;
    virtual bool start(MediaKind kind) = 0;
    virtual bool stop(QByteArray *bytes) = 0;
    virtual bool captureStill(QByteArray *bytes) = 0;
    virtual double level() const = 0;
    virtual bool clipCapped() const = 0;
    virtual bool pendingStop() const = 0;
    virtual bool takePending(QByteArray *bytes) = 0;
    virtual void setVideoOutput(QObject *) {}
    virtual void setQuality(const QString &) {}
    virtual QByteArray posterBytes() const { return {}; }
    virtual int durationMs() const { return 0; }
};

class ClockSource
{
public:
    virtual ~ClockSource() = default;
    virtual QDateTime utcNow() const = 0;
    virtual QDateTime wallNow() const = 0;
};

class LocationSource
{
public:
    virtual ~LocationSource() = default;
    virtual std::optional<CaptureCoords> coords() const = 0;
    virtual double accuracyM() const = 0;
    virtual QString placeName() const = 0;
    /// GNSS timestamp, Unix ms. 0 means none. Echo-equal to wall_ms is
    /// rejected (K39 section 9).
    virtual qint64 fixTimestampMs() const { return 0; }
};

class StorageSource
{
public:
    virtual ~StorageSource() = default;
    virtual bool canAccept(qint64 bytes) const = 0;
    /// Video start at quality "smooth" | "standard". Default: same as canAccept(1).
    virtual bool canAcceptVideo(const QString &quality) const
    {
        Q_UNUSED(quality);
        return canAccept(1);
    }
    /// used/(used+free) >= 0.80 on the capture volume. Warn, do not refuse.
    virtual bool shouldWarn() const { return false; }
};

/// In-memory fixture source.
class FakeMediaSource : public MediaSource
{
public:
    QByteArray voiceBytes{QByteArrayLiteral("VOICE")};
    QByteArray photoBytes{QByteArrayLiteral("PHOTO")};
    QByteArray videoBytes{QByteArrayLiteral("VIDEO")};
    QByteArray posterJpeg{QByteArrayLiteral("POSTER")};
    int encodedDurationMs{1000};
    int requestedWidth{0};
    int requestedHeight{0};
    int requestedFps{0};
    bool audioTrack{false};
    QString lastQuality;

    void setMicDenied(bool denied) { m_micDenied = denied; }
    void setCameraDenied(bool denied) { m_cameraDenied = denied; }
    void setClipCapped(bool capped) { m_clipCapped = capped; }
    void setCaptureStillFails(bool fails) { m_stillFails = fails; }
    void setLevel(double level) { m_level = level; }
    void setPendingStop(bool pending) { m_pendingStop = pending; }
    /// In-flight poster still during video pendingStop. Poster only; never the clip.
    void completeInFlightStill()
    {
        if (m_active != MediaKind::Video)
            return;
    }
    int startCount() const { return m_startCount; }
    void setQuality(const QString &quality) override { lastQuality = quality; }
    QByteArray posterBytes() const override { return posterJpeg; }
    int durationMs() const override { return encodedDurationMs; }

    bool permitted(MediaKind kind) const override
    {
        if (kind == MediaKind::Voice)
            return !m_micDenied;
        return !m_cameraDenied;
    }

    bool start(MediaKind kind) override
    {
        ++m_startCount;
        if (!permitted(kind))
            return false;
        m_active = kind;
        m_recording = kind == MediaKind::Voice || kind == MediaKind::Video;
        if (kind == MediaKind::Video) {
            requestedWidth = 1920;
            requestedHeight = 1080;
            requestedFps = lastQuality == QLatin1String("standard") ? 30 : 60;
            audioTrack = true;
        }
        return true;
    }

    bool stop(QByteArray *bytes) override
    {
        if (!m_recording)
            return false;
        m_recording = false;
        if (m_pendingStop)
            return false;
        if (bytes) {
            if (m_active == MediaKind::Voice)
                *bytes = voiceBytes;
            else
                *bytes = videoBytes;
        }
        return true;
    }

    bool captureStill(QByteArray *bytes) override
    {
        ++m_startCount;
        m_active = MediaKind::Photo;
        if (m_stillFails || !permitted(MediaKind::Photo))
            return false;
        if (m_pendingStop)
            return false;
        if (bytes)
            *bytes = photoBytes;
        return true;
    }

    double level() const override { return m_level; }
    bool clipCapped() const override { return m_clipCapped; }
    bool pendingStop() const override { return m_pendingStop; }
    bool takePending(QByteArray *bytes) override
    {
        if (m_pendingStop)
            return false;
        if (bytes) {
            if (m_active == MediaKind::Voice)
                *bytes = voiceBytes;
            else if (m_active == MediaKind::Photo)
                *bytes = photoBytes;
            else
                *bytes = videoBytes;
        }
        return true;
    }

private:
    bool m_micDenied{false};
    bool m_cameraDenied{false};
    bool m_clipCapped{false};
    bool m_stillFails{false};
    bool m_recording{false};
    bool m_pendingStop{false};
    MediaKind m_active{MediaKind::Voice};
    int m_startCount{0};
    double m_level{0};
};

class FakeClockSource : public ClockSource
{
public:
    QDateTime utc{QDateTime(QDate(2026, 9, 28), QTime(17, 3, 11), QTimeZone::UTC)};
    QDateTime wall{QDateTime(QDate(2026, 9, 28), QTime(14, 3, 11),
                             QTimeZone::fromSecondsAheadOfUtc(-3 * 3600))};

    QDateTime utcNow() const override { return utc; }
    QDateTime wallNow() const override { return wall; }
};

class SystemClockSource : public ClockSource
{
public:
    QDateTime utcNow() const override { return QDateTime::currentDateTimeUtc(); }
    QDateTime wallNow() const override { return QDateTime::currentDateTime(); }
};

class FakeLocationSource : public LocationSource
{
public:
    std::optional<CaptureCoords> coords() const override { return m_coords; }
    double accuracyM() const override { return m_accuracyM; }
    QString placeName() const override { return m_placeName; }

    void setCoords(std::optional<CaptureCoords> coords) { m_coords = coords; }
    void setAccuracyM(double m) { m_accuracyM = m; }
    void setPlaceName(QString name) { m_placeName = std::move(name); }
    void setFixTimestampMs(qint64 ms) { m_fixMs = ms; }
    qint64 fixTimestampMs() const override { return m_fixMs; }

private:
    std::optional<CaptureCoords> m_coords;
    double m_accuracyM{0};
    QString m_placeName;
    qint64 m_fixMs{0};
};

class FakeStorageSource : public StorageSource
{
public:
    void setFull(bool full) { m_full = full; }
    void setWarn(bool warn) { m_warn = warn; }
    void setMaxBytes(qint64 bytes) { m_maxBytes = bytes; }
    bool canAccept(qint64 bytes) const override
    {
        if (m_full)
            return false;
        if (m_maxBytes >= 0 && bytes > m_maxBytes)
            return false;
        return true;
    }
    bool shouldWarn() const override { return m_warn; }

private:
    bool m_full{false};
    bool m_warn{false};
    qint64 m_maxBytes{-1};
};
