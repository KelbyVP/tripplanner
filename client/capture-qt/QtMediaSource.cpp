#include "capture-qt/QtMediaSource.h"
#include "capture/CaptureKindTable.h"
#include "capture/CaptureTakePark.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioInput>
#include <QAudioSource>
#include <QBuffer>
#include <QCamera>
#include <QCameraFormat>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QImageCapture>
#include <QImageWriter>
#include <QTransform>
#include <QIODevice>
#include <QCameraDevice>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QMediaFormat>
#include <QMediaRecorder>
#include <QObject>
#include <QSize>
#include <QTemporaryFile>
#include <QUrl>
#include <QVideoFrame>
#include <QVideoSink>

#include <cmath>
#include <memory>

QImage uprightViewfinderFrame(const QImage &image, QtVideo::Rotation rotation)
{
    if (image.isNull() || rotation == QtVideo::Rotation::None)
        return image;
    QTransform turn;
    switch (rotation) {
    case QtVideo::Rotation::Clockwise90:
        turn.rotate(90);
        break;
    case QtVideo::Rotation::Clockwise180:
        turn.rotate(180);
        break;
    case QtVideo::Rotation::Clockwise270:
        turn.rotate(270);
        break;
    case QtVideo::Rotation::None:
        break;
    }
    return image.transformed(turn);
}

int uprightDegreesForHold(int displayDegrees)
{
    int d = displayDegrees % 360;
    if (d < 0)
        d += 360;
    return (360 - d) % 360;
}

QtVideo::Rotation rotationFromDegrees(int degrees)
{
    int d = degrees % 360;
    if (d < 0)
        d += 360;
    switch (d) {
    case 90:
        return QtVideo::Rotation::Clockwise90;
    case 180:
        return QtVideo::Rotation::Clockwise180;
    case 270:
        return QtVideo::Rotation::Clockwise270;
    default:
        return QtVideo::Rotation::None;
    }
}

#ifdef Q_OS_ANDROID
#include <QtCore/private/qandroidextras_p.h>
#endif

int androidDisplayDegrees()
{
#ifdef Q_OS_ANDROID
    QJniObject context = QtAndroidPrivate::context();
    if (!context.isValid())
        return 0;
    QJniObject service = QJniObject::fromString(QStringLiteral("window"));
    QJniObject windowManager = context.callObjectMethod(
        "getSystemService", "(Ljava/lang/String;)Ljava/lang/Object;",
        service.object<jstring>());
    if (!windowManager.isValid())
        return 0;
    QJniObject display = windowManager.callObjectMethod(
        "getDefaultDisplay", "()Landroid/view/Display;");
    if (!display.isValid())
        return 0;
    const int rotation = display.callMethod<jint>("getRotation");
    if (rotation < 0 || rotation > 3)
        return 0;
    return rotation * 90;
#else
    return 0;
#endif
}

namespace {

bool offscreen()
{
    return QGuiApplication::platformName() == QLatin1String("offscreen");
}

// The Pixel opened c2.google.hevc.encoder, queued no camera frame, and
// avcodec_send_frame(NULL) never returned, so StoppedState never arrived.
// Qt treats an empty device-type list as "no hardware encoder".
void useSoftwareVideoEncoder()
{
#ifdef Q_OS_ANDROID
    qputenv("QT_FFMPEG_ENCODING_HW_DEVICE_TYPES", ",");
#endif
}

#ifdef Q_OS_ANDROID
const struct SoftwareVideoEncoderInit {
    SoftwareVideoEncoderInit() { useSoftwareVideoEncoder(); }
} softwareVideoEncoderInit;
#endif

// An empty HW list is not enough on Android: this libavcodec has no
// software H.264 or HEVC encoder, so H265 falls through to nothing.
// mpeg4_mediacodec is the same flush hang, which is why the HW list stays empty.
void applyRecordedVideoFormat(QMediaFormat &fmt)
{
    fmt.setFileFormat(QMediaFormat::MPEG4);
    fmt.setAudioCodec(QMediaFormat::AudioCodec::AAC);
#ifdef Q_OS_ANDROID
    fmt.setVideoCodec(QMediaFormat::VideoCodec::MPEG4);
    qInfo("[VIDEO_PATH] recorded video codec mpeg4");
#else
    fmt.setVideoCodec(QMediaFormat::VideoCodec::H265);
    if (!fmt.isSupported(QMediaFormat::Encode))
        fmt.setVideoCodec(QMediaFormat::VideoCodec::H264);
#endif
}

QCameraDevice deviceForFacing(const QString &facing)
{
    const QCameraDevice::Position want = facing == QLatin1String("front")
        ? QCameraDevice::FrontFace
        : QCameraDevice::BackFace;
    const QList<QCameraDevice> inputs = QMediaDevices::videoInputs();
    for (const QCameraDevice &dev : inputs) {
        if (dev.position() == want)
            return dev;
    }
    return QMediaDevices::defaultVideoInput();
}

int chooseVideoFrameRate(QCamera *camera, bool standard)
{
    int fps = standard ? 30 : 60;
    if (fps == 60) {
        bool ok60 = false;
        const auto formats = camera->cameraDevice().videoFormats();
        for (const QCameraFormat &f : formats) {
            if (f.resolution() == QSize(1920, 1080) && f.maxFrameRate() >= 60.0)
                ok60 = true;
        }
        if (!ok60) {
            fps = 30;
            qWarning("mode_effective 30");
        }
    }
    // Setting a device format on a running camera restarts it, and a clip
    // started on the losing side of that race comes back empty. The format
    // belongs to the fresh open only, before the camera starts; a preview
    // that is already running keeps the format it was opened with.
    if (!camera->isActive()) {
        QCameraFormat chosen;
        const auto formats = camera->cameraDevice().videoFormats();
        for (const QCameraFormat &f : formats) {
            if (f.resolution() == QSize(1920, 1080) && f.maxFrameRate() >= fps) {
                chosen = f;
                break;
            }
        }
        if (!chosen.isNull())
            camera->setCameraFormat(chosen);
    }
    return fps;
}

#ifdef Q_OS_ANDROID
bool androidPermissionGranted(const QString &perm)
{
    auto future = QtAndroidPrivate::checkPermission(perm);
    future.waitForFinished();
    return future.result() == QtAndroidPrivate::Authorized;
}

void androidRequestPermission(const QString &perm)
{
    auto future = QtAndroidPrivate::requestPermission(perm);
    future.waitForFinished();
}
#endif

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

QByteArray appendExifOrientation(const QByteArray &jpeg)
{
    if (jpeg.size() < 2 || quint8(jpeg.at(0)) != 0xFF || quint8(jpeg.at(1)) != 0xD8)
        return jpeg;

    constexpr quint16 kExifOrientationTag = 0x0112;
    QByteArray tiff;
    tiff.append("II");
    tiff.append(char(0x2a));
    tiff.append(char(0x00));
    tiff.append(char(0x08));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x01));
    tiff.append(char(0x00));
    tiff.append(char(kExifOrientationTag & 0xFF));
    tiff.append(char((kExifOrientationTag >> 8) & 0xFF));
    tiff.append(char(0x03));
    tiff.append(char(0x00));
    tiff.append(char(0x01));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x01));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x00));
    tiff.append(char(0x00));

    QByteArray payload;
    payload.append("Exif");
    payload.append(char(0));
    payload.append(char(0));
    payload.append(tiff);

    QByteArray app1;
    app1.append(char(0xFF));
    app1.append(char(0xE1));
    const int len = payload.size() + 2;
    app1.append(char((len >> 8) & 0xFF));
    app1.append(char(len & 0xFF));
    app1.append(payload);

    QByteArray out;
    out.append(char(0xFF));
    out.append(char(0xD8));
    out.append(app1);
    out.append(jpeg.constData() + 2, jpeg.size() - 2);
    return out;
}

QByteArray encodeJpeg92(const QImage &image)
{
    if (image.isNull())
        return {};
    // Android stills often arrive as YUV / RGBA8888; QImageWriter("jpeg")
    // rejects those and returned {} — harvestStill then finished an empty
    // take and the session toasted "Need the camera" with the camera open.
    const QImage rgb = (image.format() == QImage::Format_RGB32)
        ? image
        : image.convertToFormat(QImage::Format_RGB32);
    if (rgb.isNull())
        return {};
    QByteArray jpeg;
    QBuffer buf(&jpeg);
    if (!buf.open(QIODevice::WriteOnly))
        return {};
    QImageWriter writer(&buf, "jpeg");
    writer.setQuality(92);
    if (!writer.write(rgb))
        return {};
    buf.close();
    return appendExifOrientation(jpeg);
}

} // namespace

struct QtMediaSource::Impl : QObject {
    QMediaCaptureSession session;
    std::unique_ptr<QAudioInput> input;
    std::unique_ptr<QMediaRecorder> recorder;
    std::unique_ptr<QAudioSource> probe;
    std::unique_ptr<LevelSink> sink;
    std::unique_ptr<QCamera> camera;
    std::unique_ptr<QImageCapture> imageCapture;
    QString path;
    QString tempPath;
    QByteArray result;
    bool recording{false};
    bool pendingStop{false};
    bool harvested{false};
    bool failed{false};
    // Bounded in-flight still rescues (error / empty encode). Session still
    // owns the 7.5 s backstop via retryStill(); this only covers the fast path
    // that previously finished an empty take and skipped that backstop.
    int stillRescueAttempts{0};
    bool previewing{false};
    bool clipCapped{false};
    MediaKind kind{MediaKind::Voice};
    double level{0};
    QByteArray poster;
    int durationMs{0};

    ~Impl()
    {
        session.setVideoOutput(nullptr);
        session.setCamera(nullptr);
        session.setImageCapture(nullptr);
        session.setRecorder(nullptr);
        session.setAudioInput(nullptr);
        if (camera)
            camera->stop();
        if (probe) {
            probe->stop();
            probe.reset();
        }
        sink.reset();
        if (!path.isEmpty())
            QFile::remove(path);
    }

    void setupVoice()
    {
        kind = MediaKind::Voice;
        input = std::make_unique<QAudioInput>();
        recorder = std::make_unique<QMediaRecorder>();
        session.setAudioInput(input.get());
        session.setRecorder(recorder.get());
        connect(recorder.get(), &QMediaRecorder::errorOccurred, this,
                [this](QMediaRecorder::Error, const QString &) {
                    failed = true;
                    recording = false;
                    if (pendingStop)
                        harvest();
                });
        connect(recorder.get(), &QMediaRecorder::recorderStateChanged, this,
                [this](QMediaRecorder::RecorderState state) {
                    if (state == QMediaRecorder::StoppedState)
                        harvest();
                });
        connect(recorder.get(), &QMediaRecorder::actualLocationChanged, this,
                [this](const QUrl &) {
                    if (recorder->recorderState() == QMediaRecorder::StoppedState)
                        harvest();
                });
    }

    void setupPhoto(const QCameraDevice &preferred)
    {
        kind = MediaKind::Photo;
        camera = preferred.isNull()
            ? std::make_unique<QCamera>()
            : std::make_unique<QCamera>(preferred);
        imageCapture = std::make_unique<QImageCapture>();
        session.setCamera(camera.get());
        session.setImageCapture(imageCapture.get());
        connect(imageCapture.get(), &QImageCapture::imageCaptured, this,
                [this](int, const QImage &image) { finishStill(image); });
        connect(imageCapture.get(), &QImageCapture::errorOccurred, this,
                [this](int, QImageCapture::Error, const QString &msg) {
                    failed = true;
                    if (kind == MediaKind::Video)
                        return;
                    // Keep the take parked. Finishing with empty bytes used to clear
                    // pendingStop with empty bytes so CaptureSession toasted
                    // "Need the camera" ~3 s in and never reached retryStill.
                    if (!pendingStop || harvested)
                        return;
                    qWarning("still imageCapture error: %s; keeping take parked",
                             qPrintable(msg));
                    requestStillRescue();
                });
        connect(camera.get(), &QCamera::errorOccurred, this,
                [this](QCamera::Error, const QString &msg) {
                    failed = true;
                    recording = false;
                    if (kind == MediaKind::Video)
                        return;
                    if (!pendingStop || harvested)
                        return;
                    qWarning("still camera error: %s; keeping take parked",
                             qPrintable(msg));
                    requestStillRescue();
                });
        connect(camera.get(), &QCamera::activeChanged, this, [this](bool active) {
            if (active && pendingStop && !harvested && imageCapture
                && kind == MediaKind::Photo)
                imageCapture->capture();
        });
    }

    void setupVideoCamera(const QCameraDevice &preferred)
    {
        kind = MediaKind::Video;
        camera = preferred.isNull()
            ? std::make_unique<QCamera>()
            : std::make_unique<QCamera>(preferred);
        session.setCamera(camera.get());
        connect(camera.get(), &QCamera::errorOccurred, this,
                [this](QCamera::Error, const QString &) {
                    failed = true;
                    recording = false;
                });
    }

    void setupVideoRecorder()
    {
        input = std::make_unique<QAudioInput>();
        recorder = std::make_unique<QMediaRecorder>();
        session.setAudioInput(input.get());
        session.setRecorder(recorder.get());
        connect(recorder.get(), &QMediaRecorder::errorOccurred, this,
                [this](QMediaRecorder::Error err, const QString &what) {
                    qInfo("[VIDEO_PATH] recorder error %d %s", int(err), qUtf8Printable(what));
                    failed = true;
                    recording = false;
                    if (pendingStop)
                        harvest();
                });
        connect(recorder.get(), &QMediaRecorder::recorderStateChanged, this,
                [this](QMediaRecorder::RecorderState state) {
                    qInfo("[VIDEO_PATH] recorder state %d", int(state));
                    if (state == QMediaRecorder::StoppedState)
                        harvest();
                });
        connect(recorder.get(), &QMediaRecorder::actualLocationChanged, this,
                [this](const QUrl &) {
                    if (recorder->recorderState() == QMediaRecorder::StoppedState)
                        harvest();
                });
        connect(recorder.get(), &QMediaRecorder::durationChanged, this,
                [this](qint64 ms) {
                    if (durationMs == 0 || ms / 1000 != durationMs / 1000)
                        qInfo("[VIDEO_PATH] duration %lld", static_cast<long long>(ms));
                    durationMs = int(ms);
                    const int kClipCapS = 180;
                    if (ms >= qint64(kClipCapS) * 1000) {
                        clipCapped = true;
                        if (recording && recorder)
                            recorder->stop();
                    }
                });
    }

    void dropRecorder()
    {
        session.setRecorder(nullptr);
        session.setAudioInput(nullptr);
        recorder.reset();
        input.reset();
        if (!path.isEmpty()) {
            QFile::remove(path);
            path.clear();
        }
    }

    void fillTake(MediaTake *take) const
    {
        if (!take)
            return;
        take->bytes = result;
        take->poster = poster;
        take->durationMs = durationMs;
        take->clipCapped = clipCapped;
        take->tempPath = tempPath;
    }

    bool takeReady() const
    {
        if (kind == MediaKind::Video)
            return !tempPath.isEmpty();
        return !result.isEmpty();
    }

    void harvest()
    {
        if (!finishParkedTake(harvested, pendingStop))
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
        if (recorder) {
            const QUrl actual = recorder->actualLocation();
            if (actual.isLocalFile())
                p = actual.toLocalFile();
            durationMs = int(qBound(qint64(0), recorder->duration(),
                                     qint64(CaptureKindTable::clipCapMs())));
            if (durationMs >= CaptureKindTable::clipCapMs())
                clipCapped = true;
        }
        if (kind == MediaKind::Video) {
            tempPath = p;
            if (p != path && !path.isEmpty())
                QFile::remove(path);
            path.clear();
            grabPoster();
            return;
        }
        QFile file(p);
        if (file.open(QIODevice::ReadOnly))
            result = file.readAll();
        file.remove();
        if (p != path && !path.isEmpty())
            QFile::remove(path);
        path.clear();
    }

    void grabPoster()
    {
        // Runs only from harvest(), after the recorder reached StoppedState.
        // Grabbing a frame while the recorder runs disconnects the phone
        // camera: the preview freezes and the clip lands empty. The poster is
        // therefore left empty for the whole recording and is taken from the
        // still-running viewfinder once the clip is final.
        QVideoSink *vsink = session.videoSink();
        const QVideoFrame frame = vsink ? vsink->videoFrame() : QVideoFrame();
        const QImage raw = frame.isValid() ? frame.toImage() : QImage();
        if (raw.isNull())
            return;
        const int held = int(frame.rotation())
            + uprightDegreesForHold(androidDisplayDegrees());
        poster = encodeJpeg92(uprightViewfinderFrame(raw, rotationFromDegrees(held)));
    }

    void harvestStill(const QByteArray &jpeg)
    {
        if (harvested)
            return;
        // Never finish an empty still: that is the "Need the camera" empty
        // harvest path with the camera still open. Leave pendingStop set so
        // requestStillRescue / session retryStill can land a real frame.
        if (jpeg.isEmpty()) {
            qWarning("harvestStill refused empty jpeg; take stays parked");
            return;
        }
        harvested = true;
        pendingStop = false;
        result = jpeg;
    }

    void requestStillRescue()
    {
        if (!pendingStop || harvested || kind != MediaKind::Photo)
            return;
        if (stillRescueAttempts >= 1)
            return;
        if (!camera || !camera->isActive() || !imageCapture)
            return;
        ++stillRescueAttempts;
        failed = false;
        qWarning("still rescue re-request attempt=%d", stillRescueAttempts);
        imageCapture->capture();
    }

    void finishStill(const QImage &image)
    {
        if (kind == MediaKind::Video) {
            poster = encodeJpeg92(image);
            return;
        }
        if (image.isNull()) {
            qWarning("still imageCaptured null frame; keeping take parked");
            requestStillRescue();
            return;
        }
        const QByteArray jpeg = encodeJpeg92(image);
        if (jpeg.isEmpty()) {
            qWarning("still JPEG encode failed; keeping take parked");
            requestStillRescue();
            return;
        }
        harvestStill(jpeg);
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
    if (m_impl->recording || m_impl->pendingStop) {
        if (m_impl->recorder)
            m_impl->recorder->stop();
        if (m_impl->camera)
            m_impl->camera->stop();
    }
    if (!m_impl->path.isEmpty()) {
        QFile::remove(m_impl->path);
        if (m_impl->recorder) {
            const QUrl actual = m_impl->recorder->actualLocation();
            if (actual.isLocalFile())
                QFile::remove(actual.toLocalFile());
        }
    }
    if (!m_impl->tempPath.isEmpty())
        QFile::remove(m_impl->tempPath);
    m_impl.reset();
}

void QtMediaSource::applicationStateChanged() {}

bool QtMediaSource::probe() const
{
    return !offscreen();
}

bool QtMediaSource::permitted(MediaKind kind) const
{
    if (offscreen())
        return false;
    if (kind == MediaKind::Voice) {
#ifdef Q_OS_ANDROID
        if (!androidPermissionGranted(QStringLiteral("android.permission.RECORD_AUDIO")))
            return false;
#endif
        QAudioInput input;
        return !input.device().isNull();
    }
    if (kind == MediaKind::Photo || kind == MediaKind::Video) {
#ifdef Q_OS_ANDROID
        if (!androidPermissionGranted(QStringLiteral("android.permission.CAMERA")))
            return false;
        if (kind == MediaKind::Video
            && !androidPermissionGranted(QStringLiteral("android.permission.RECORD_AUDIO")))
            return false;
#endif
        // A stack QCamera while the preview camera is active destroys that
        // session on the Pixel. Device presence is the default input.
        if (m_impl && m_impl->camera && !m_impl->camera->cameraDevice().isNull())
            return true;
        return !QMediaDevices::defaultVideoInput().isNull();
    }
    return false;
}

bool QtMediaSource::requestPermission(MediaKind kind)
{
    if (offscreen())
        return false;
#ifdef Q_OS_ANDROID
    if (kind == MediaKind::Voice) {
        androidRequestPermission(QStringLiteral("android.permission.RECORD_AUDIO"));
    } else if (kind == MediaKind::Photo) {
        androidRequestPermission(QStringLiteral("android.permission.CAMERA"));
    } else if (kind == MediaKind::Video) {
        androidRequestPermission(QStringLiteral("android.permission.CAMERA"));
        androidRequestPermission(QStringLiteral("android.permission.RECORD_AUDIO"));
    }
#endif
    return permitted(kind);
}

void QtMediaSource::discardCaptureFiles()
{
    if (!m_impl)
        return;
    if (m_impl->recorder) {
        const QUrl actual = m_impl->recorder->actualLocation();
        if (actual.isLocalFile())
            QFile::remove(actual.toLocalFile());
    }
    if (!m_impl->path.isEmpty())
        QFile::remove(m_impl->path);
    if (!m_impl->tempPath.isEmpty())
        QFile::remove(m_impl->tempPath);
    m_impl->path.clear();
    m_impl->tempPath.clear();
}

bool QtMediaSource::abortStart()
{
    if (m_impl) {
        discardCaptureFiles();
        m_impl.reset();
    }
    return false;
}

void QtMediaSource::abort()
{
    if (!m_impl)
        return;
    if (m_impl->recorder) {
        const QUrl actual = m_impl->recorder->actualLocation();
        if (actual.isLocalFile())
            QFile::remove(actual.toLocalFile());
    }
    if (!m_impl->path.isEmpty())
        QFile::remove(m_impl->path);
    if (!m_impl->tempPath.isEmpty())
        QFile::remove(m_impl->tempPath);
    m_impl->path.clear();
    m_impl->tempPath.clear();
    if (m_impl->previewing && m_impl->camera) {
        m_impl->dropRecorder();
        m_impl->pendingStop = false;
        m_impl->recording = false;
        m_impl->harvested = false;
        m_impl->failed = false;
        m_impl->stillRescueAttempts = 0;
        m_impl->result.clear();
        m_impl->kind = MediaKind::Photo;
        return;
    }
    m_impl.reset();
}

void QtMediaSource::setVideoOutput(QObject *output)
{
    m_videoOutput = output;
    if (m_impl)
        m_impl->session.setVideoOutput(output);
}

bool QtMediaSource::preview(MediaKind kind)
{
    useSoftwareVideoEncoder();
    if (kind != MediaKind::Video || !permitted(MediaKind::Photo))
        return false;
    if (m_impl && (m_impl->recording || m_impl->pendingStop))
        return false;
    if (m_impl && m_impl->camera && m_impl->previewing && m_impl->recorder
        && !m_impl->imageCapture)
        return true;
    m_impl = std::make_unique<Impl>();
    m_impl->setupVideoCamera(deviceForFacing(m_facing));
    if (m_impl->camera->cameraDevice().isNull())
        return abortStart();
    if (m_videoOutput)
        m_impl->session.setVideoOutput(m_videoOutput);
    const bool standard = m_quality == QLatin1String("standard");
    const int fps = chooseVideoFrameRate(m_impl->camera.get(), standard);
    m_impl->setupVideoRecorder();
    if (!m_impl->recorder->isAvailable())
        return abortStart();
    QMediaFormat fmt;
    applyRecordedVideoFormat(fmt);
    m_impl->recorder->setMediaFormat(fmt);
    m_impl->recorder->setVideoResolution(QSize(1920, 1080));
    m_impl->recorder->setVideoFrameRate(fps);
    m_impl->recorder->setVideoBitRate(standard ? 9000000 : 16000000);
    m_impl->recorder->setAudioChannelCount(2);
    m_impl->camera->start();
    if (m_impl->failed)
        return abortStart();
    m_impl->previewing = true;
    m_impl->kind = MediaKind::Video;
    qInfo("[VIDEO_PATH] preview started, recorder attached before the camera");
    return true;
}

bool QtMediaSource::start(MediaKind kind)
{
    if (!permitted(kind))
        return false;
    if (kind == MediaKind::Voice)
        return startVoice();
    if (kind == MediaKind::Photo)
        return startPhoto();
    if (kind == MediaKind::Video)
        return startVideo();
    return false;
}

bool QtMediaSource::startVoice()
{
    if (m_impl && (m_impl->recording || m_impl->pendingStop))
        return false;
    m_impl = std::make_unique<Impl>();
    m_impl->setupVoice();
    if (!m_impl->recorder->isAvailable() || m_impl->input->device().isNull())
        return abortStart();

    QMediaFormat fmt;
    fmt.setFileFormat(QMediaFormat::Mpeg4Audio);
    fmt.setAudioCodec(QMediaFormat::AudioCodec::AAC);
    m_impl->recorder->setMediaFormat(fmt);
    m_impl->recorder->setQuality(QMediaRecorder::HighQuality);

    QTemporaryFile tmp(QDir::temp().filePath(QStringLiteral("tp-voice-XXXXXX.m4a")));
    tmp.setAutoRemove(false);
    if (!tmp.open())
        return abortStart();
    m_impl->path = tmp.fileName();
    tmp.close();
    m_impl->recorder->setOutputLocation(QUrl::fromLocalFile(m_impl->path));
    m_impl->recorder->record();
    if (m_impl->failed
        || m_impl->recorder->recorderState() != QMediaRecorder::RecordingState
        || m_impl->recorder->error() != QMediaRecorder::NoError)
        return abortStart();

    m_impl->recording = true;
    const QAudioDevice dev = m_impl->input->device();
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

bool QtMediaSource::startPhoto()
{
    if (m_impl && m_impl->camera && m_impl->previewing
        && !m_impl->recording && !m_impl->pendingStop) {
        m_impl->kind = MediaKind::Photo;
        return true;
    }
    if (m_impl && (m_impl->recording || m_impl->pendingStop))
        return false;
    m_impl = std::make_unique<Impl>();
    m_impl->setupPhoto(deviceForFacing(m_facing));
    if (m_impl->camera->cameraDevice().isNull())
        return abortStart();
    if (m_videoOutput)
        m_impl->session.setVideoOutput(m_videoOutput);
    m_impl->camera->start();
    if (m_impl->failed)
        return abortStart();
    m_impl->previewing = true;
    return true;
}

bool QtMediaSource::ensurePhoto()
{
    if (m_impl && m_impl->camera)
        return true;
    return startPhoto();
}

bool QtMediaSource::startVideo()
{
    useSoftwareVideoEncoder();
    if (m_impl && (m_impl->recording || m_impl->pendingStop))
        return false;
    const bool keep = m_impl && m_impl->camera && m_impl->previewing
        && !m_impl->recording && !m_impl->pendingStop;
    const bool standard = m_quality == QLatin1String("standard");
    int fps = standard ? 30 : 60;
    auto openTemp = [this]() {
        QTemporaryFile tmp(QDir::temp().filePath(QStringLiteral("tp-video-XXXXXX.mp4")));
        tmp.setAutoRemove(false);
        if (!tmp.open())
            return false;
        m_impl->path = tmp.fileName();
        tmp.close();
        m_impl->recorder->setOutputLocation(QUrl::fromLocalFile(m_impl->path));
        return true;
    };
    if (!keep) {
        m_impl = std::make_unique<Impl>();
        m_impl->setupVideoCamera(deviceForFacing(m_facing));
        if (m_impl->camera->cameraDevice().isNull())
            return abortStart();
        if (m_videoOutput)
            m_impl->session.setVideoOutput(m_videoOutput);
        fps = chooseVideoFrameRate(m_impl->camera.get(), standard);
        m_impl->kind = MediaKind::Video;
        m_impl->setupVideoRecorder();
        if (!m_impl->recorder->isAvailable())
            return abortStart();
        QMediaFormat fmt;
        applyRecordedVideoFormat(fmt);
        m_impl->recorder->setMediaFormat(fmt);
        m_impl->recorder->setVideoResolution(QSize(1920, 1080));
        m_impl->recorder->setVideoFrameRate(fps);
        m_impl->recorder->setVideoBitRate(standard ? 9000000 : 16000000);
        m_impl->recorder->setAudioChannelCount(2);
        if (!openTemp())
            return abortStart();
        m_impl->camera->start();
        if (m_impl->failed)
            return abortStart();
        m_impl->previewing = true;
    } else {
        qInfo("[VIDEO_PATH] keep recorder already attached");
        m_impl->result.clear();
        m_impl->harvested = false;
        m_impl->failed = false;
        m_impl->pendingStop = false;
        m_impl->poster.clear();
        m_impl->durationMs = 0;
        m_impl->clipCapped = false;
        m_impl->tempPath.clear();
        m_impl->kind = MediaKind::Video;
        if (!m_impl->recorder || !m_impl->recorder->isAvailable())
            return false;
        if (!openTemp())
            return false;
        qInfo("[VIDEO_PATH] keep after setOutputLocation");
    }
    qInfo("[VIDEO_PATH] before record keep=%d", int(keep));
    m_impl->recorder->record();
    qInfo("[VIDEO_PATH] after record state=%d err=%d",
          int(m_impl->recorder->recorderState()),
          int(m_impl->recorder->error()));
    if (m_impl->failed
        || m_impl->recorder->recorderState() != QMediaRecorder::RecordingState
        || m_impl->recorder->error() != QMediaRecorder::NoError) {
        if (keep) {
            m_impl->dropRecorder();
            m_impl->kind = MediaKind::Photo;
            return false;
        }
        return abortStart();
    }
    m_impl->recording = true;
    // The poster waits for the stop. On the Pixel, setupVideoRecorder()
    // against an already-started camera destroyed QtCamera2 and the
    // ImageReader then hit maxImages. The recorder is attached in preview,
    // before camera->start(). grabPoster() runs from harvest.
    return true;
}

bool QtMediaSource::stop(MediaTake *take)
{
    if (!m_impl)
        return false;
    const bool onRecorder = m_impl->recorder
        && (m_impl->recording || m_impl->pendingStop
            || (m_impl->harvested && m_impl->kind != MediaKind::Photo));
    if (onRecorder) {
        if (m_impl->probe) {
            m_impl->probe->stop();
            m_impl->probe.reset();
        }
        m_impl->sink.reset();
        m_impl->level = 0;
        auto finishRecorder = [&]() {
            m_impl->harvest();
            m_impl->fillTake(take);
            const bool ok = m_impl->takeReady();
            if (ok && take)
                m_impl->tempPath.clear();
            if (m_impl->kind == MediaKind::Video && m_impl->previewing
                && m_impl->camera) {
                m_impl->recording = false;
                m_impl->pendingStop = false;
                return ok;
            }
            m_impl.reset();
            return ok;
        };
        if (m_impl->recorder->recorderState() == QMediaRecorder::StoppedState)
            return finishRecorder();
        m_impl->pendingStop = true;
        m_impl->recording = false;
        m_impl->recorder->stop();
        if (!m_impl->pendingStop)
            return finishRecorder();
        return false;
    }
    if (m_impl->camera)
        m_impl->camera->stop();
    m_impl->fillTake(take);
    const bool ok = m_impl->takeReady();
    if (ok && take)
        m_impl->tempPath.clear();
    m_impl.reset();
    return ok;
}

bool QtMediaSource::pendingStop() const
{
    return m_impl && m_impl->pendingStop;
}

bool QtMediaSource::takePending(MediaTake *take)
{
    if (!m_impl || m_impl->pendingStop)
        return false;
    m_impl->fillTake(take);
    const bool ok = m_impl->takeReady();
    if (ok && take)
        m_impl->tempPath.clear();
    if ((m_impl->kind == MediaKind::Photo || m_impl->kind == MediaKind::Video)
        && m_impl->previewing) {
        m_impl->result.clear();
        m_impl->harvested = false;
        return ok;
    }
    m_impl.reset();
    return ok;
}

bool QtMediaSource::captureStill(MediaTake *take)
{
    if (!permitted(MediaKind::Photo))
        return false;
    if (!ensurePhoto())
        return false;
    if (m_impl->pendingStop)
        return false;
    m_impl->kind = MediaKind::Photo;
    m_impl->failed = false;
    m_impl->stillRescueAttempts = 0;
    // QImageCapture::capture() is fatal on this phone. The Pixel 10 Pro XL
    // (Android 17, Qt 6.11.1) disconnects the camera client as the still
    // starts, then QtCamera2.finalizeStillPhoto calls createCaptureRequest
    // on a null CameraDevice and the process dies (CameraBackground).
    // The viewfinder is already producing frames. Encode the current one
    // and hand it back so the session commits without that still routine.
    QVideoSink *sink = m_impl->session.videoSink();
    const QVideoFrame frame = sink ? sink->videoFrame() : QVideoFrame();
    const QImage raw = frame.isValid() ? frame.toImage() : QImage();
    // frame.rotation() is the sensor correction and does not change when the
    // phone turns. uprightDegreesForHold adds the display rotation so a
    // landscape hold is not saved on its side.
    const int displayHold = androidDisplayDegrees();
    const int held = int(frame.rotation()) + uprightDegreesForHold(displayHold);
    const QImage image = uprightViewfinderFrame(raw, rotationFromDegrees(held));
    const QByteArray jpeg = encodeJpeg92(image);
    if (jpeg.isEmpty() || !take) {
        qWarning("viewfinder still unavailable valid=%d", frame.isValid() ? 1 : 0);
        return false;
    }
    m_impl->result = jpeg;
    m_impl->harvested = false;
    m_impl->pendingStop = false;
    take->bytes = jpeg;
    take->holdDegrees = displayHold;
    qWarning("still from viewfinder bytes=%lld %dx%d",
             static_cast<long long>(jpeg.size()), image.width(), image.height());
    return true;
}

bool QtMediaSource::retryStill()
{
    if (!m_impl || m_impl->kind != MediaKind::Photo || !m_impl->pendingStop
        || m_impl->harvested || !m_impl->imageCapture || !m_impl->camera)
        return false;
    if (!m_impl->camera->isActive())
        return false;
    // The parked take stays parked; this only asks the still-active camera for
    // the frame again. imageCaptured/errorOccurred land on the same impl and
    // the session's tick harvests whatever arrives.
    m_impl->failed = false;
    m_impl->imageCapture->capture();
    return true;
}

double QtMediaSource::level() const
{
    return m_impl ? m_impl->level : 0;
}

void QtMediaSource::setQuality(const QString &quality)
{
    if (quality == QLatin1String("smooth") || quality == QLatin1String("standard"))
        m_quality = quality;
}

void QtMediaSource::setFacing(const QString &facing)
{
    if (facing != QLatin1String("front") && facing != QLatin1String("rear"))
        return;
    m_facing = facing;
    if (!m_impl || !m_impl->camera || m_impl->recording || m_impl->pendingStop)
        return;
    const QCameraDevice dev = deviceForFacing(m_facing);
    if (dev.isNull())
        return;
    if (dev.id() == m_impl->camera->cameraDevice().id())
        return;
    // Restarts the active camera on the other lens. The still-capture
    // request is what disconnects the Android camera, so this only
    // changes the device.
    m_impl->camera->setCameraDevice(dev);
}

MediaTake QtMediaSource::sample() const
{
    MediaTake t;
    if (!m_impl)
        return t;
    t.poster = m_impl->poster;
    t.durationMs = m_impl->durationMs;
    t.clipCapped = m_impl->clipCapped;
    t.tempPath = m_impl->tempPath;
    t.bytes = m_impl->result;
    return t;
}
