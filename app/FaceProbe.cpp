// Device-only arm64 probe. Windows ctest must not link this file.
// fail closed on fatal error
//
// Detection and embedding are the production YunetDetector and SfaceEmbedder.
// The log lines below are what app/tools/build-android.ps1 matches:
// "qt loaded", "yunet faces", "sface dim".
#include "FaceProbe.h"
#include "faces/FaceModelSpec.h"
#include "vision-onnx/OrtSession.h"
#include "vision-onnx/SfaceEmbedder.h"
#include "vision-onnx/YunetDetector.h"

#ifdef __ANDROID__
#include <android/log.h>
#endif

#include <cstdio>
#include <exception>

#include <QByteArray>
#include <QDebug>
#include <QDirIterator>
#include <QFile>
#include <QImage>
#include <QString>

namespace {

void probeLog(const char *line)
{
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_INFO, "TP_FACE_PROBE", "%s", line);
#endif
    qInfo("%s", line);
}

void probeWarn(const char *line)
{
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_WARN, "TP_FACE_PROBE", "%s", line);
#endif
    qWarning("%s", line);
}

QByteArray loadAsset(const char *suffix)
{
    QDirIterator it(QStringLiteral(":/"), QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        if (!path.endsWith(QLatin1String(suffix)))
            continue;
        QFile f(path);
        if (f.open(QIODevice::ReadOnly))
            return f.readAll();
    }
    return {};
}

} // namespace

FaceProbeWorker::FaceProbeWorker(QObject *parent)
    : QThread(parent)
{
}

FaceProbeWorker::~FaceProbeWorker()
{
    requestInterruption();
    wait(3000);
}

void FaceProbeWorker::run()
{
    probeLog("TP_FACE_PROBE qt loaded");
    if (isInterruptionRequested())
        return;

    if (!ortEnsure()) {
        probeWarn("TP_FACE_PROBE FAIL libonnxruntime dlopen or api lookup failed");
        emit probeFinished(false, QStringLiteral("libonnxruntime init failed"));
        return;
    }

    if (isInterruptionRequested())
        return;

    YunetDetector yunet(QStringLiteral("yunet.onnx"));
    if (!yunet.ready() || isInterruptionRequested()) {
        probeWarn("TP_FACE_PROBE FAIL YuNet load failed or interrupted");
        emit probeFinished(false, QStringLiteral("YuNet load failed"));
        return;
    }

    SfaceEmbedder sface(QStringLiteral("sface.onnx"));
    if (!sface.ready() || isInterruptionRequested()) {
        probeWarn("TP_FACE_PROBE FAIL SFace load failed or interrupted");
        emit probeFinished(false, QStringLiteral("SFace load failed"));
        return;
    }

    if (isInterruptionRequested())
        return;

    const QByteArray jpg = loadAsset("probe_face.jpg");
    if (jpg.isEmpty()) {
        probeWarn("TP_FACE_PROBE FAIL probe_face.jpg missing");
        emit probeFinished(false, QStringLiteral("probe_face.jpg missing"));
        return;
    }

    const QImage src = QImage::fromData(jpg, "JPG");
    if (src.isNull() || src.width() < 8 || src.height() < 8) {
        probeWarn("TP_FACE_PROBE FAIL probe_face.jpg decode failed");
        emit probeFinished(false, QStringLiteral("probe_face.jpg decode failed"));
        return;
    }

    try {
        const QVector<DetectedFace> faces = yunet.detect(jpg);
        {
            char line[80];
            std::snprintf(line, sizeof(line), "TP_FACE_PROBE yunet faces %d",
                          static_cast<int>(faces.size()));
            probeLog(line);
        }
        if (faces.isEmpty()) {
            probeWarn("TP_FACE_PROBE FAIL YuNet found no face");
            emit probeFinished(false, QStringLiteral("YuNet found no face"));
            return;
        }

        if (isInterruptionRequested())
            return;

        const QVector<float> embedding = sface.embed(jpg, faces.front());
        {
            char line[80];
            std::snprintf(line, sizeof(line), "TP_FACE_PROBE sface dim %d",
                          static_cast<int>(embedding.size()));
            probeLog(line);
        }
        if (embedding.size() != kSfaceDim) {
            probeWarn("TP_FACE_PROBE FAIL SFace dim is not 128");
            emit probeFinished(false, QStringLiteral("SFace dim is not 128"));
            return;
        }

        probeLog("TP_FACE_PROBE PASS Hardware gate verified successfully");
        emit probeFinished(true, QString());
    } catch (const std::exception &ex) {
        probeWarn(ex.what());
        emit probeFinished(false, QString::fromUtf8(ex.what()));
    }
}
