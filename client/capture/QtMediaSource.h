#pragma once

#include "capture/CaptureSources.h"

#include <QObject>
#include <memory>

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
    bool start(MediaKind kind) override;
    bool stop(QByteArray *bytes) override;
    bool captureStill(QByteArray *bytes) override;
    double level() const override;
    bool clipCapped() const override;
    bool pendingStop() const override;
    bool takePending(QByteArray *bytes) override;
    void setVideoOutput(QObject *output) override;
    void setQuality(const QString &quality) override;
    QByteArray posterBytes() const override;
    int durationMs() const override;

private:
    bool abortStart();
    bool startVoice();
    bool startPhoto();
    bool startVideo();
    bool ensurePhoto();

    struct Impl;
    std::unique_ptr<Impl> m_impl;
    QObject *m_videoOutput{nullptr};
    QString m_quality{QStringLiteral("smooth")};
    QByteArray m_poster;
    int m_durationMs{0};
    bool m_clipCapped{false};
};
