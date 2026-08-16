#pragma once

#include "CaptureSources.h"

#include <QByteArray>
#include <QObject>
#include <QString>

class QAudioInput;
class QMediaCaptureSession;
class QMediaRecorder;

/// App-only Multimedia body for MediaSource. Core keeps the abstract.
class QtMediaSource : public QObject, public MediaSource
{
    Q_OBJECT

public:
    explicit QtMediaSource(QObject *parent = nullptr);
    ~QtMediaSource() override;

    bool probe() const;

    bool micGranted() const override;
    bool cameraGranted() const override;
    double level() const override;
    bool start(const QString &kind) override;
    QByteArray stop() override;
    QByteArray takePhoto() override;
    qint64 durationMs() const override;
    QByteArray posterJpeg() const override;

private:
    void resetSession();
    bool beginVoice();
    void onRecordError();

    QMediaCaptureSession *m_session{nullptr};
    QAudioInput *m_audio{nullptr};
    QMediaRecorder *m_recorder{nullptr};
    QString m_outputPath;
    qint64 m_durationMs{0};
    double m_level{0};
    bool m_recordFailed{false};
};
