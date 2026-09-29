#pragma once

#include "capture/CaptureSources.h"

#include <QImage>
#include <QObject>
#include <QtMultimedia/qtvideo.h>
#include <memory>

/// Pixels the traveler saw. QVideoFrame::toImage() does not apply rotation(),
/// so a landscape hold was saved on its side. Degrees are clockwise.
QImage uprightViewfinderFrame(const QImage &image, QtVideo::Rotation rotation);

/// Extra clockwise degrees so a landscape hold is not saved as a portrait
/// buffer. Display 0 (natural portrait) adds nothing. Display 90 adds 270.
int uprightDegreesForHold(int displayDegrees);

class QtMediaSource : public MediaSource
{
public:
    QtMediaSource();
    ~QtMediaSource() override;
    QtMediaSource(const QtMediaSource &) = delete;
    QtMediaSource &operator=(const QtMediaSource &) = delete;

    bool probe() const;
    /// Screen-off / hidden / suspended must not finalize. Documented no-op.
    void applicationStateChanged();

    bool permitted(MediaKind kind) const override;
    bool requestPermission(MediaKind kind) override;
    bool start(MediaKind kind) override;
    bool preview(MediaKind kind) override;
    bool stop(MediaTake *take) override;
    bool captureStill(MediaTake *take) override;
    double level() const override;
    bool pendingStop() const override;
    bool takePending(MediaTake *take) override;
    void setVideoOutput(QObject *output) override;
    void setQuality(const QString &quality) override;
    void setFacing(const QString &facing) override;
    MediaTake sample() const override;
    void abort() override;
    bool retryStill() override;

private:
    bool abortStart();
    void discardCaptureFiles();
    bool startVoice();
    bool startPhoto();
    bool startVideo();
    bool ensurePhoto();

    struct Impl;
    std::unique_ptr<Impl> m_impl;
    QObject *m_videoOutput{nullptr};
    QString m_quality{QStringLiteral("smooth")};
    QString m_facing{QStringLiteral("rear")};
};
