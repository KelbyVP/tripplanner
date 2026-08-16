#include "QtMediaSource.h"

#include <QAudio>
#include <QAudioFormat>
#include <QAudioInput>
#include <QAudioSource>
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

double peakFromPcm16(const QByteArray &bytes)
{
    if (bytes.size() < 2)
        return 0;
    const auto *samples = reinterpret_cast<const qint16 *>(bytes.constData());
    const int count = bytes.size() / int(sizeof(qint16));
    double peak = 0;
    for (int i = 0; i < count; ++i) {
        const double a = qAbs(double(samples[i]) / 32768.0);
        if (a > peak)
            peak = a;
    }
    return qBound(0.0, peak, 1.0);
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
    stopLevelProbe();
    m_level = 0;
    delete m_recorder;
    m_recorder = nullptr;
    delete m_audio;
    m_audio = nullptr;
    delete m_session;
    m_session = nullptr;
    m_outputPath.clear();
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
    recorder->setQuality(QMediaRecorder::NormalQuality);

    const QString path = QDir::temp().filePath(
        QStringLiteral("tp-voice-%1.m4a")
            .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)));
    recorder->setOutputLocation(QUrl::fromLocalFile(path));

    recorder->record();
    if (recorder->error() != QMediaRecorder::NoError) {
        delete recorder;
        delete audio;
        delete session;
        return false;
    }

    m_session = session;
    m_audio = audio;
    m_recorder = recorder;
    m_outputPath = path;
    startLevelProbe();
    return true;
}

void QtMediaSource::startLevelProbe()
{
    stopLevelProbe();
    QAudioFormat fmt;
    fmt.setSampleRate(16000);
    fmt.setChannelCount(1);
    fmt.setSampleFormat(QAudioFormat::Int16);
    if (!fmt.isValid())
        return;
    auto *probe = new QAudioSource(fmt, this);
    QIODevice *dev = probe->start();
    if (!dev || probe->error() != QAudio::NoError) {
        delete probe;
        return;
    }
    m_probe = probe;
    m_probeDev = dev;
    connect(m_probeDev, &QIODevice::readyRead, this, &QtMediaSource::onProbeReady);
}

void QtMediaSource::stopLevelProbe()
{
    if (m_probeDev) {
        disconnect(m_probeDev, nullptr, this, nullptr);
        m_probeDev = nullptr;
    }
    if (m_probe) {
        m_probe->stop();
        delete m_probe;
        m_probe = nullptr;
    }
    m_level = 0;
}

void QtMediaSource::onProbeReady()
{
    if (!m_probeDev)
        return;
    m_level = peakFromPcm16(m_probeDev->readAll());
}
