#include "QtMediaSource.h"

#include <QAudioDevice>
#include <QAudioInput>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QIODevice>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QMediaFormat>
#include <QMediaRecorder>
#include <QUrl>
#include <QUuid>

namespace {

bool platformIsOffscreen()
{
    const QByteArray plat = qgetenv("QT_QPA_PLATFORM");
    return plat.compare("offscreen", Qt::CaseInsensitive) == 0;
}

} // namespace

QtMediaSource::QtMediaSource(QObject *parent)
    : QObject(parent)
{
}

QtMediaSource::~QtMediaSource()
{
    resetSession();
}

bool QtMediaSource::probe() const
{
    // Offscreen has no capture device. A hardware take would hang ctest.
    if (platformIsOffscreen())
        return false;
    return !QMediaDevices::audioInputs().isEmpty();
}

bool QtMediaSource::micGranted() const
{
    return probe();
}

bool QtMediaSource::cameraGranted() const
{
    return false;
}

double QtMediaSource::level() const
{
    return m_level;
}

bool QtMediaSource::start(const QString &kind)
{
    resetSession();
    m_durationMs = 0;
    if (kind != QLatin1String("voice"))
        return false;
    if (!probe())
        return false;
    return beginVoice();
}

QByteArray QtMediaSource::stop()
{
    if (!m_recorder)
        return {};
    const bool failed = m_recordFailed
        || m_recorder->error() != QMediaRecorder::NoError;
    m_durationMs = m_recorder->duration();
    m_recorder->stop();
    QElapsedTimer timer;
    timer.start();
    while (m_recorder->recorderState() != QMediaRecorder::StoppedState
           && timer.elapsed() < 4000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
    }
    if (m_durationMs <= 0)
        m_durationMs = m_recorder->duration();
    QString path = m_recorder->actualLocation().toLocalFile();
    if (path.isEmpty())
        path = m_outputPath;
    QByteArray bytes;
    QFile f(path);
    if (f.open(QIODevice::ReadOnly))
        bytes = f.readAll();
    f.remove();
    if (!m_outputPath.isEmpty() && m_outputPath != path)
        QFile::remove(m_outputPath);
    resetSession();
    if (failed)
        return {};
    return bytes;
}

QByteArray QtMediaSource::takePhoto()
{
    return {};
}

qint64 QtMediaSource::durationMs() const
{
    if (m_recorder)
        return m_recorder->duration();
    return m_durationMs;
}

QByteArray QtMediaSource::posterJpeg() const
{
    return {};
}

void QtMediaSource::resetSession()
{
    m_level = 0;
    m_recordFailed = false;
    delete m_recorder;
    m_recorder = nullptr;
    delete m_audio;
    m_audio = nullptr;
    delete m_session;
    m_session = nullptr;
    m_outputPath.clear();
}

void QtMediaSource::onRecordError()
{
    m_recordFailed = true;
}

bool QtMediaSource::beginVoice()
{
    auto *session = new QMediaCaptureSession(this);
    auto *audio = new QAudioInput(this);
    auto *recorder = new QMediaRecorder(this);
    session->setAudioInput(audio);
    session->setRecorder(recorder);

    QMediaFormat format;
    format.setFileFormat(QMediaFormat::Mpeg4Audio);
    format.setAudioCodec(QMediaFormat::AudioCodec::AAC);
    recorder->setMediaFormat(format);
    recorder->setEncodingMode(QMediaRecorder::ConstantBitRateEncoding);
    recorder->setAudioSampleRate(48000);
    recorder->setAudioChannelCount(1);
    recorder->setAudioBitRate(64000);

    const QString path = QDir::temp().filePath(
        QStringLiteral("tp-voice-%1.m4a")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
    recorder->setOutputLocation(QUrl::fromLocalFile(path));

    QObject::connect(recorder, &QMediaRecorder::errorOccurred, this,
                     &QtMediaSource::onRecordError);

    recorder->record();
    QElapsedTimer timer;
    timer.start();
    while (!m_recordFailed && recorder->error() == QMediaRecorder::NoError
           && recorder->recorderState() != QMediaRecorder::RecordingState
           && timer.elapsed() < 1000) {
        // A press-release during the wait must not run stopVoice while idle.
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 50);
    }
    if (m_recordFailed || recorder->error() != QMediaRecorder::NoError
        || recorder->recorderState() != QMediaRecorder::RecordingState) {
        delete recorder;
        delete audio;
        delete session;
        return false;
    }

    m_session = session;
    m_audio = audio;
    m_recorder = recorder;
    m_outputPath = path;
    return true;
}
