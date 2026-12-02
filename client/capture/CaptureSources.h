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

class SystemClockSource : public ClockSource
{
public:
    QDateTime utcNow() const override { return QDateTime::currentDateTimeUtc(); }
    QDateTime wallNow() const override { return QDateTime::currentDateTime(); }
};
