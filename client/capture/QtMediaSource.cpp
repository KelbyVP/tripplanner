#include "capture/QtMediaSource.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioInput>
#include <QAudioSource>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QIODevice>
#include <QMediaCaptureSession>
#include <QMediaFormat>
#include <QMediaRecorder>
#include <QObject>
#include <QTemporaryFile>
#include <QUrl>

#include <cmath>
#include <memory>

namespace {

bool offscreen()
{
    return QGuiApplication::platformName() == QLatin1String("offscreen");
}

class LevelSink : public QIODevice
{
public:
    LevelSink(double *level, QAudioFormat format, QObject *parent = nullptr)
        : QIODevice(parent)
        , m_level(level)
        , m_format(std::move(format))
    {
        open(QIODevice::WriteOnly);
    }

protected:
    qint64 readData(char *, qint64) override { return -1; }

    qint64 writeData(const char *data, qint64 len) override
    {
        if (!m_level || len <= 0)
            return len;
        double acc = 0;
        int n = 0;
        if (m_format.sampleFormat() == QAudioFormat::Float) {
            n = int(len / int(sizeof(float)));
            const auto *s = reinterpret_cast<const float *>(data);
            for (int i = 0; i < n; ++i)
                acc += double(s[i]) * s[i];
        } else {
            n = int(len / int(sizeof(qint16)));
            const auto *s = reinterpret_cast<const qint16 *>(data);
            for (int i = 0; i < n; ++i) {
                const double v = s[i] / 32768.0;
                acc += v * v;
            }
        }
        if (n > 0)
            *m_level = qBound(0.0, std::sqrt(acc / n), 1.0);
        return len;
    }

private:
    double *m_level{nullptr};
    QAudioFormat m_format;
};

} // namespace

struct QtMediaSource::Impl : QObject {
    QMediaCaptureSession session;
    QAudioInput input;
    QMediaRecorder recorder;
    std::unique_ptr<QAudioSource> probe;
    std::unique_ptr<LevelSink> sink;
    QString path;
    QByteArray result;
    bool recording{false};
    bool pendingStop{false};
    bool harvested{false};
    bool failed{false};
    double level{0};

    Impl()
    {
        session.setAudioInput(&input);
        session.setRecorder(&recorder);
        connect(&recorder, &QMediaRecorder::errorOccurred, this,
                [this](QMediaRecorder::Error, const QString &) {
                    failed = true;
                    recording = false;
                    if (pendingStop)
                        harvest();
                });
        connect(&recorder, &QMediaRecorder::recorderStateChanged, this,
                [this](QMediaRecorder::RecorderState state) {
                    if (state == QMediaRecorder::StoppedState)
                        harvest();
                });
        connect(&recorder, &QMediaRecorder::actualLocationChanged, this,
                [this](const QUrl &) {
                    if (recorder.recorderState() == QMediaRecorder::StoppedState)
                        harvest();
                });
    }

    void harvest()
    {
        if (harvested)
            return;
        harvested = true;
        pendingStop = false;
        recording = false;
        level = 0;
        if (probe) {
            probe->stop();
            probe.reset();
        }
        sink.reset();
        QString p = path;
        const QUrl actual = recorder.actualLocation();
        if (actual.isLocalFile())
            p = actual.toLocalFile();
        QFile file(p);
        if (file.open(QIODevice::ReadOnly))
            result = file.readAll();
        file.remove();
        if (p != path && !path.isEmpty())
            QFile::remove(path);
        path.clear();
    }
};

QtMediaSource::QtMediaSource() = default;

QtMediaSource::~QtMediaSource()
{
    if (!m_impl)
        return;
    if (m_impl->probe) {
        m_impl->probe->stop();
        m_impl->probe.reset();
    }
    if (m_impl->recording || m_impl->pendingStop)
        m_impl->recorder.stop();
    if (!m_impl->path.isEmpty()) {
        QFile::remove(m_impl->path);
        const QUrl actual = m_impl->recorder.actualLocation();
        if (actual.isLocalFile())
            QFile::remove(actual.toLocalFile());
    }
    m_impl.reset();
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
    if (offscreen())
        return false;
    QAudioInput input;
    return !input.device().isNull();
}

bool QtMediaSource::abortStart()
{
    if (m_impl) {
        if (!m_impl->path.isEmpty())
            QFile::remove(m_impl->path);
        m_impl.reset();
    }
    return false;
}

bool QtMediaSource::start(MediaKind kind)
{
    if (!permitted(kind))
        return false;
    if (m_impl && (m_impl->recording || m_impl->pendingStop))
        return false;

    m_impl = std::make_unique<Impl>();
    if (!m_impl->recorder.isAvailable() || m_impl->input.device().isNull())
        return abortStart();

    QMediaFormat fmt;
    fmt.setFileFormat(QMediaFormat::Mpeg4Audio);
    fmt.setAudioCodec(QMediaFormat::AudioCodec::AAC);
    m_impl->recorder.setMediaFormat(fmt);
    m_impl->recorder.setQuality(QMediaRecorder::HighQuality);

    QTemporaryFile tmp(QDir::temp().filePath(QStringLiteral("tp-voice-XXXXXX.m4a")));
    tmp.setAutoRemove(false);
    if (!tmp.open())
        return abortStart();
    m_impl->path = tmp.fileName();
    tmp.close();
    m_impl->recorder.setOutputLocation(QUrl::fromLocalFile(m_impl->path));
    m_impl->recorder.record();
    if (m_impl->failed
        || m_impl->recorder.recorderState() != QMediaRecorder::RecordingState
        || m_impl->recorder.error() != QMediaRecorder::NoError)
        return abortStart();

    m_impl->recording = true;
    const QAudioDevice dev = m_impl->input.device();
    if (!dev.isNull()) {
        const QAudioFormat probeFmt = dev.preferredFormat();
        m_impl->sink = std::make_unique<LevelSink>(&m_impl->level, probeFmt);
        m_impl->probe = std::make_unique<QAudioSource>(dev, probeFmt);
        m_impl->probe->start(m_impl->sink.get());
        if (m_impl->probe->error() != QtAudio::NoError) {
            m_impl->probe->stop();
            m_impl->probe.reset();
            m_impl->sink.reset();
        }
    }
    return true;
}

bool QtMediaSource::stop(QByteArray *bytes)
{
    if (!m_impl || (!m_impl->recording && !m_impl->pendingStop && !m_impl->harvested))
        return false;
    if (m_impl->probe) {
        m_impl->probe->stop();
        m_impl->probe.reset();
    }
    m_impl->sink.reset();
    m_impl->level = 0;
    if (m_impl->recorder.recorderState() == QMediaRecorder::StoppedState) {
        m_impl->harvest();
        if (bytes)
            *bytes = m_impl->result;
        const bool ok = !m_impl->result.isEmpty();
        m_impl.reset();
        return ok;
    }
    m_impl->pendingStop = true;
    m_impl->recording = false;
    m_impl->recorder.stop();
    if (!m_impl->pendingStop) {
        if (bytes)
            *bytes = m_impl->result;
        const bool ok = !m_impl->result.isEmpty();
        m_impl.reset();
        return ok;
    }
    return false;
}

bool QtMediaSource::pendingStop() const
{
    return m_impl && m_impl->pendingStop;
}

bool QtMediaSource::takePending(QByteArray *bytes)
{
    if (!m_impl || m_impl->pendingStop)
        return false;
    if (bytes)
        *bytes = m_impl->result;
    const bool ok = !m_impl->result.isEmpty();
    m_impl.reset();
    return ok;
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
