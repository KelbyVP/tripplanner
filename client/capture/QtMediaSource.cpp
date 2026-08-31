#include "capture/QtMediaSource.h"

#include <QAudioInput>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QMediaCaptureSession>
#include <QMediaFormat>
#include <QMediaRecorder>
#include <QTemporaryFile>
#include <QThread>
#include <QUrl>

namespace {

bool offscreen()
{
    return QGuiApplication::platformName() == QLatin1String("offscreen");
}

} // namespace

struct QtMediaSource::Impl {
    QMediaCaptureSession session;
    QAudioInput input;
    QMediaRecorder recorder;
    QString path;
    bool recording{false};
    double level{0};

    Impl()
    {
        session.setAudioInput(&input);
        session.setRecorder(&recorder);
    }
};

QtMediaSource::QtMediaSource() = default;

QtMediaSource::~QtMediaSource()
{
    if (m_impl && m_impl->recording) {
        QByteArray ignore;
        stop(&ignore);
    }
}

void QtMediaSource::applicationStateChanged() {}

bool QtMediaSource::probe() const
{
    return !offscreen();
}

bool QtMediaSource::permitted(MediaKind kind) const
{
    if (kind != MediaKind::Voice)
        return false;
    return !offscreen();
}

bool QtMediaSource::start(MediaKind kind)
{
    if (!permitted(kind))
        return false;
    if (m_impl && m_impl->recording)
        return false;

    m_impl = std::make_unique<Impl>();
    if (!m_impl->recorder.isAvailable()) {
        m_impl.reset();
        return false;
    }

    QMediaFormat fmt;
    fmt.setFileFormat(QMediaFormat::Mpeg4Audio);
    fmt.setAudioCodec(QMediaFormat::AudioCodec::AAC);
    m_impl->recorder.setMediaFormat(fmt);
    m_impl->recorder.setQuality(QMediaRecorder::HighQuality);

    QTemporaryFile tmp(QDir::temp().filePath(QStringLiteral("tp-voice-XXXXXX.m4a")));
    tmp.setAutoRemove(false);
    if (!tmp.open()) {
        m_impl.reset();
        return false;
    }
    m_impl->path = tmp.fileName();
    tmp.close();
    m_impl->recorder.setOutputLocation(QUrl::fromLocalFile(m_impl->path));
    m_impl->recorder.record();
    if (m_impl->recorder.error() != QMediaRecorder::NoError
        && m_impl->recorder.recorderState() != QMediaRecorder::RecordingState) {
        m_impl.reset();
        return false;
    }
    m_impl->recording = true;
    m_impl->level = 0.5;
    return true;
}

bool QtMediaSource::stop(QByteArray *bytes)
{
    if (!m_impl || !m_impl->recording)
        return false;
    m_impl->recording = false;
    m_impl->level = 0;
    m_impl->recorder.stop();
    int spins = 0;
    while (m_impl->recorder.recorderState() != QMediaRecorder::StoppedState && spins < 50) {
        QCoreApplication::processEvents();
        QThread::msleep(20);
        ++spins;
    }
    QString path = m_impl->path;
    const QUrl actual = m_impl->recorder.actualLocation();
    if (actual.isLocalFile())
        path = actual.toLocalFile();
    QByteArray data;
    QFile file(path);
    if (file.open(QIODevice::ReadOnly))
        data = file.readAll();
    file.remove();
    if (path != m_impl->path)
        QFile::remove(m_impl->path);
    m_impl.reset();
    if (bytes)
        *bytes = data;
    return !data.isEmpty();
}

bool QtMediaSource::captureStill(QByteArray *)
{
    return false;
}

double QtMediaSource::level() const
{
    return m_impl ? m_impl->level : 0;
}

bool QtMediaSource::clipCapped() const
{
    return false;
}
