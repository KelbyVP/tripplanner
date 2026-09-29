#pragma once

#include "capture/CaptureIndex.h"

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QObject>
#include <QString>
#include <QTime>
#include <QTimeZone>
#include <QUuid>

#include <optional>

/// Brief 15 sensor / clock / location / storage seams.

enum class MediaKind { Voice, Photo, Video };

/// One harvested take. Video fills tempPath and leaves the recorder file
/// on disk; voice/photo fill bytes. sample() is non-consuming.
/// spliceFailed: the source could not splice EXIF orientation into a JPEG
/// payload (seam spec §2.6 row 5). One flag on the one take struct (K37);
/// the session owns the audible marker and commits the raw bytes anyway -
/// the take is never dropped over a failed splice.
struct MediaTake {
    QByteArray bytes;
    QByteArray poster;
    int durationMs{0};
    bool clipCapped{false};
    bool spliceFailed{false};
    QString tempPath;
    /// Capture-time display orientation (degrees). Photo fills it from the
    /// display hold so the session can persist it for NEW takes only.
    int holdDegrees{0};
};

/// The one sensor seam (Brief 15 K4/K20/K34). Picture, video, and voice are all
/// adapters behind this one contract - there is no second capture stack and no
/// per-kind source class. A fourth kind adds MediaKind + kind-table rows and,
/// only if its capture shape needs one, new default-false verbs per the entry
/// rule below (retryStill precedent); it never adds a parallel target.
///
/// Lifecycle is three phases, and the grouping is law, not only a comment:
///
/// | Phase            | Methods | Contract |
/// |------------------|---------|----------|
/// | arm              | permitted(kind), requestPermission(kind), start(kind), setVideoOutput, setQuality | start() arms hardware for the kind. Camera kinds share one preview impl. Voice arms fresh per take. requestPermission raises the OS consent dialog when needed. |
/// | capture / record | captureStill(take) (photo), stop(take) (voice/video), level(), sample() | Parking contract, three outcomes: (1) return true - finished synchronously (rare); (2) return false and pendingStop() == true - parked, the session waits on the tick; (3) return false and pendingStop() == false - plain refusal (recorder never opened, camera died before park). The session MUST distinguish (2) from (3) via pendingStop(), never by the return value alone. Outcome (3): tip-faithful kDenied state, a C++ toast sentence, a "capture take refused kind=..." log marker - the take never enters saving. |
/// | harvest          | pendingStop(), takePending(take), abort(), retryStill() | takePending() pulls the finished MediaTake and clears the park. abort() discards. retryStill() is the optional rescue capability, default false; the session asks the source whether a rescue exists before it aborts. |
///
/// New-verb entry rule: a new MediaSource method must declare its phase in this
/// comment and land with a default that preserves prior behavior for kinds that
/// do not implement it (default-false / no-op). retryStill() is the capability
/// precedent (spec M6). Methods never land outside the three phases.
///
/// commit has no MediaSource method and must never gain one. Commit belongs to
/// CaptureSession -> CaptureIndex: commitTake is the only CaptureRecord builder
/// and FileCaptureIndex::commitFile is the only writer of media bytes + index
/// row + clock observation.
class MediaSource
{
public:
    virtual ~MediaSource() = default;
    virtual bool permitted(MediaKind kind) const = 0;
    /// Raise the OS consent dialog when needed. Default: re-check permitted().
    /// Android capture path must override; a toast-only refusal is a defect.
    virtual bool requestPermission(MediaKind kind) { return permitted(kind); }
    virtual bool start(MediaKind kind) = 0;
    /// Open a viewfinder without attaching a still capture or an encoder.
    /// Default refuses. Take video uses this so the photo ImageReader is
    /// never in the session that later records.
    virtual bool preview(MediaKind) { return false; }
    virtual bool stop(MediaTake *take) = 0;
    virtual bool captureStill(MediaTake *take) = 0;
    virtual double level() const = 0;
    virtual bool pendingStop() const = 0;
    virtual bool takePending(MediaTake *take) = 0;
    virtual void setVideoOutput(QObject *) {}
    virtual void setQuality(const QString &) {}
    /// "front" or "rear". Default keeps the current lens. A source with one
    /// camera ignores a facing it does not have.
    virtual void setFacing(const QString &) {}
    virtual MediaTake sample() const { return {}; }
    virtual void abort() {}
    /// Re-request a still that never landed, on the still-active camera.
    /// Default: no rescue capability (the session then aborts the take).
    virtual bool retryStill() { return false; }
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
    // There is no fix timestamp here on purpose. W5 struck it on 2026-09-06:
    // the only stamp Qt Positioning can hand back is the platform's own
    // system-clock copy, and a clock cannot corroborate itself.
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
    int sampleDurationMs{0};
    int requestedWidth{0};
    int requestedHeight{0};
    int requestedFps{0};
    bool audioTrack{false};
    QString lastQuality;
    QString facingSeen{QStringLiteral("rear")};

    void setMicDenied(bool denied) { m_micDenied = denied; }
    void setCameraDenied(bool denied) { m_cameraDenied = denied; }
    void setGrantOnRequest(bool grant) { m_grantOnRequest = grant; }
    void setClipCapped(bool capped) { m_clipCapped = capped; }
    void setCaptureStillFails(bool fails) { m_stillFails = fails; }
    void setLevel(double level) { m_level = level; }
    void setPendingStop(bool pending) { m_pendingStop = pending; }
    /// Rescue knobs for the still backstop. setRescueDelivers: the re-request
    /// lands the take (pendingStop clears). setRescueStalls: each re-request
    /// is accepted but the take still never arrives. setRescueAllKinds: the
    /// capability answers for a non-photo kind too (the session asks every
    /// kind; sources that do not opt in keep the default photo-only gate).
    void setRescueDelivers(bool deliver) { m_rescueDeliver = deliver; }
    void setRescueStalls(int stalls) { m_rescueStalls = stalls; }
    void setRescueAllKinds(bool all) { m_rescueAllKinds = all; }
    /// Plain stop refusal (parking outcome 3 on the stop legs): recording,
    /// but the recorder never opens; pendingStop stays false. The session
    /// must emit "capture take refused kind=..." and never save.
    void setStopRefusal(bool refusal) { m_stopRefusal = refusal; }
    /// Fabricates the failing INPUT for seam spec §2.6 row 5: the take's
    /// bytes could not be EXIF-spliced. The fake only sets the payload flag;
    /// the session owns the "capture exif splice failed; committing raw"
    /// marker and the raw commit - the fake never emits it.
    void setUnsplicableExif(bool unsplicable) { m_unsplicableExif = unsplicable; }
    /// The temp path handed to the last video take, for orphan-temp pins.
    QString lastTempPath() const { return m_lastTempPath; }
    int rescues() const { return m_rescues; }
    int startCount() const { return m_startCount; }
    int permissionRequests() const { return m_permissionRequests; }
    void setQuality(const QString &quality) override { lastQuality = quality; }
    void setFacing(const QString &facing) override { facingSeen = facing; }

    bool permitted(MediaKind kind) const override
    {
        if (kind == MediaKind::Voice)
            return !m_micDenied;
        return !m_cameraDenied;
    }

    bool requestPermission(MediaKind kind) override
    {
        ++m_permissionRequests;
        if (m_grantOnRequest) {
            if (kind == MediaKind::Voice)
                m_micDenied = false;
            else
                m_cameraDenied = false;
        }
        return permitted(kind);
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
            sampleDurationMs = 0;
        }
        return true;
    }

    bool stop(MediaTake *take) override
    {
        if (!m_recording)
            return false;
        if (m_stopRefusal)
            return false;
        m_recording = false;
        if (m_pendingStop)
            return false;
        fillTake(take);
        return true;
    }

    bool captureStill(MediaTake *take) override
    {
        ++m_startCount;
        m_active = MediaKind::Photo;
        if (m_stillFails || !permitted(MediaKind::Photo))
            return false;
        if (m_pendingStop)
            return false;
        fillTake(take);
        return true;
    }

    double level() const override { return m_level; }
    bool pendingStop() const override { return m_pendingStop; }
    bool takePending(MediaTake *take) override
    {
        if (m_pendingStop)
            return false;
        fillTake(take);
        return true;
    }

    MediaTake sample() const override
    {
        MediaTake t;
        t.poster = posterJpeg;
        t.durationMs = sampleDurationMs < 0 ? 0 : sampleDurationMs;
        t.clipCapped = m_clipCapped || t.durationMs >= 180000;
        return t;
    }

    void abort() override
    {
        m_pendingStop = false;
        m_recording = false;
    }

    bool retryStill() override
    {
        if (!m_pendingStop || (!m_rescueAllKinds && m_active != MediaKind::Photo))
            return false;
        ++m_rescues;
        if (m_rescueStalls > 0) {
            --m_rescueStalls;
            return true;
        }
        if (!m_rescueDeliver)
            return false;
        m_pendingStop = false;
        return true;
    }

private:
    QString writeClipTemp(const QByteArray &bytes)
    {
        const QString path = QDir::temp().filePath(
            QLatin1String("tp-fake-")
            + QUuid::createUuid().toString(QUuid::WithoutBraces)
            + QLatin1String(".mp4"));
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return {};
        file.write(bytes);
        m_lastTempPath = path;
        return path;
    }

    void fillTake(MediaTake *take)
    {
        if (!take)
            return;
        *take = {};
        take->poster = posterJpeg;
        take->durationMs = encodedDurationMs;
        take->clipCapped = m_clipCapped;
        take->spliceFailed = m_unsplicableExif;
        if (m_active == MediaKind::Voice)
            take->bytes = voiceBytes;
        else if (m_active == MediaKind::Photo)
            take->bytes = photoBytes;
        else {
            take->tempPath = writeClipTemp(videoBytes);
            take->clipCapped = m_clipCapped || encodedDurationMs >= 180000;
        }
    }

    bool m_micDenied{false};
    bool m_cameraDenied{false};
    bool m_grantOnRequest{false};
    bool m_clipCapped{false};
    bool m_stillFails{false};
    bool m_recording{false};
    bool m_pendingStop{false};
    bool m_rescueDeliver{false};
    bool m_rescueAllKinds{false};
    bool m_stopRefusal{false};
    bool m_unsplicableExif{false};
    int m_rescueStalls{0};
    int m_rescues{0};
    MediaKind m_active{MediaKind::Voice};
    int m_startCount{0};
    int m_permissionRequests{0};
    double m_level{0};
    mutable QString m_lastTempPath;
};

class FakeClockSource : public ClockSource
{
public:
    QDateTime utc{QDateTime::fromString(QStringLiteral("2026-09-28T17:03:11Z"), Qt::ISODate)};
    QDateTime wall{QDateTime::fromString(QStringLiteral("2026-09-28T14:03:11-03:00"), Qt::ISODate)};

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

private:
    std::optional<CaptureCoords> m_coords;
    double m_accuracyM{0};
    QString m_placeName;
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
