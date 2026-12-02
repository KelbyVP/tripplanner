// Device-only arm64 probe. Windows ctest must not link this file.
// fail closed on fatal error
#include "FaceProbe.h"
#include "vision-onnx/OrtRuntime.h"
#include "faces/YunetDecode.h"
#include "vision-onnx/OrtSession.h"

#include <dlfcn.h>
#ifdef __ANDROID__
#include <android/log.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>

#include <QByteArray>
#include <QDebug>
#include <QDirIterator>
#include <QFile>
#include <QImage>
#include <QtGlobal>

#define ORT_API_MANUAL_INIT
#include <onnxruntime_cxx_api.h>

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

struct FaceBox {
    float x = 0;
    float y = 0;
    float w = 0;
    float h = 0;
    float score = 0;
};

float iouOf(const FaceBox &a, const FaceBox &b)
{
    const float x1 = std::max(a.x, b.x);
    const float y1 = std::max(a.y, b.y);
    const float x2 = std::min(a.x + a.w, b.x + b.w);
    const float y2 = std::min(a.y + a.h, b.y + b.h);
    const float iw = std::max(0.f, x2 - x1);
    const float ih = std::max(0.f, y2 - y1);
    const float inter = iw * ih;
    const float uni = a.w * a.h + b.w * b.h - inter;
    if (uni <= 0.f)
        return 0.f;
    return inter / uni;
}

std::vector<FaceBox> nms(std::vector<FaceBox> &boxes, float iouThresh)
{
    std::sort(boxes.begin(), boxes.end(), [](const FaceBox &a, const FaceBox &b) {
        return a.score > b.score;
    });
    std::vector<FaceBox> keep;
    std::vector<bool> suppressed(boxes.size(), false);
    for (size_t i = 0; i < boxes.size(); ++i) {
        if (suppressed[i])
            continue;
        keep.push_back(boxes[i]);
        for (size_t j = i + 1; j < boxes.size(); ++j) {
            if (suppressed[j])
                continue;
            if (iouOf(boxes[i], boxes[j]) > iouThresh)
                suppressed[j] = true;
        }
    }
    return keep;
}

const float *tensorData(const Ort::Value &v)
{
    return v.GetTensorData<float>();
}

size_t tensorCount(const Ort::Value &v)
{
    return static_cast<size_t>(v.GetTensorTypeAndShapeInfo().GetElementCount());
}

float tensorAt(const Ort::Value &v, size_t idx)
{
    const float *p = tensorData(v);
    if (!p || idx >= tensorCount(v))
        return 0.f;
    return p[idx];
}

float sigmoid(float x)
{
    return 1.f / (1.f + std::exp(-x));
}

std::vector<FaceBox> decodeYunet(const std::vector<Ort::Value> &outs, int inW, int inH)
{
    const int strides[3] = {8, 16, 32};
    std::vector<FaceBox> candidates;
    for (int s = 0; s < 3; ++s) {
        const int stride = strides[s];
        const int featH = inH / stride;
        const int featW = inW / stride;
        const size_t total = static_cast<size_t>(featH * featW);
        const Ort::Value &clsVal = outs[static_cast<size_t>(s)];
        const Ort::Value &objVal = outs[static_cast<size_t>(3 + s)];
        const Ort::Value &boxVal = outs[static_cast<size_t>(6 + s)];
        if (tensorCount(clsVal) < total || tensorCount(objVal) < total ||
            tensorCount(boxVal) < total * 4)
            continue;
        for (int y = 0; y < featH; ++y) {
            for (int x = 0; x < featW; ++x) {
                const size_t idx = static_cast<size_t>(y * featW + x);
                const float cls = sigmoid(tensorAt(clsVal, idx));
                const float obj = sigmoid(tensorAt(objVal, idx));
                const float score = std::sqrt(cls * obj);
                if (!yunetScoreKeeps(score))
                    continue;
                const float cx = (float(x) + 0.5f) * float(stride);
                const float cy = (float(y) + 0.5f) * float(stride);
                const float dx = tensorAt(boxVal, idx * 4 + 0) * float(stride);
                const float dy = tensorAt(boxVal, idx * 4 + 1) * float(stride);
                const float dw = std::exp(tensorAt(boxVal, idx * 4 + 2)) * float(stride);
                const float dh = std::exp(tensorAt(boxVal, idx * 4 + 3)) * float(stride);
                FaceBox b;
                b.x = cx + dx - dw * 0.5f;
                b.y = cy + dy - dh * 0.5f;
                b.w = dw;
                b.h = dh;
                b.score = score;
                candidates.push_back(b);
            }
        }
    }
    return nms(candidates, kYunetNmsIou);
}

QImage letterbox(const QImage &src, int targetW, int targetH, float *scale, int *padX, int *padY)
{
    const float r = std::min(float(targetW) / float(src.width()),
                             float(targetH) / float(src.height()));
    const int newW = std::clamp(int(std::round(float(src.width()) * r)), 1, targetW);
    const int newH = std::clamp(int(std::round(float(src.height()) * r)), 1, targetH);
    *scale = r;
    *padX = (targetW - newW) / 2;
    *padY = (targetH - newH) / 2;
    QImage out(targetW, targetH, QImage::Format_RGB888);
    out.fill(Qt::black);
    const QImage scaled = src.scaled(newW, newH, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    for (int y = 0; y < newH; ++y) {
        const uchar *inLine = scaled.constScanLine(y);
        uchar *outLine = out.scanLine(*padY + y) + (*padX * 3);
        std::memcpy(outLine, inLine, static_cast<size_t>(newW * 3));
    }
    return out;
}

void fillNchwBgr(const QImage &img, std::vector<float> *blob)
{
    const int w = img.width();
    const int h = img.height();
    const int hw = w * h;
    blob->assign(static_cast<size_t>(3 * hw), 0.f);
    for (int y = 0; y < h; ++y) {
        const uchar *line = img.constScanLine(y);
        for (int x = 0; x < w; ++x) {
            const size_t i = static_cast<size_t>(y * w + x);
            const uchar r = line[x * 3 + 0];
            const uchar g = line[x * 3 + 1];
            const uchar b = line[x * 3 + 2];
            (*blob)[0 * hw + i] = float(b);
            (*blob)[1 * hw + i] = float(g);
            (*blob)[2 * hw + i] = float(r);
        }
    }
}

void fillNchwRgb(const QImage &img, std::vector<float> *blob)
{
    const int w = img.width();
    const int h = img.height();
    const int hw = w * h;
    blob->assign(static_cast<size_t>(3 * hw), 0.f);
    for (int y = 0; y < h; ++y) {
        const uchar *line = img.constScanLine(y);
        for (int x = 0; x < w; ++x) {
            const size_t i = static_cast<size_t>(y * w + x);
            (*blob)[0 * hw + i] = float(line[x * 3 + 0]);
            (*blob)[1 * hw + i] = float(line[x * 3 + 1]);
            (*blob)[2 * hw + i] = float(line[x * 3 + 2]);
        }
    }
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
    if (isInterruptionRequested()) return;

    if (!ortEnsure()) {
        probeWarn("TP_FACE_PROBE FAIL libonnxruntime dlopen or api lookup failed");
        emit probeFinished(false, QStringLiteral("libonnxruntime init failed"));
        return;
    }

    if (isInterruptionRequested()) return;

    // Step 1: Prime YuNet session into OrtRuntime
    auto yunet = OrtRuntime::instance().sessionFor(QStringLiteral("yunet.onnx"));
    if (!yunet || isInterruptionRequested()) {
        probeWarn("TP_FACE_PROBE FAIL YuNet load failed or interrupted");
        emit probeFinished(false, QStringLiteral("YuNet load failed"));
        return;
    }

    if (isInterruptionRequested()) return;

    // Step 2: Prime SFace session into OrtRuntime
    auto sface = OrtRuntime::instance().sessionFor(QStringLiteral("sface.onnx"));
    if (!sface || isInterruptionRequested()) {
        probeWarn("TP_FACE_PROBE FAIL SFace load failed or interrupted");
        emit probeFinished(false, QStringLiteral("SFace load failed"));
        return;
    }

    if (isInterruptionRequested()) return;

    // Step 3: Prime OCEC session into OrtRuntime
    auto ocec = OrtRuntime::instance().sessionFor(QStringLiteral("ocec.onnx"));
    if (!ocec || isInterruptionRequested()) {
        probeWarn("TP_FACE_PROBE FAIL OCEC load failed or interrupted");
        emit probeFinished(false, QStringLiteral("OCEC load failed"));
        return;
    }

    if (isInterruptionRequested()) return;

    // Step 4: Run inference smoke test on probe_face.jpg
    const QByteArray jpg = loadAsset("probe_face.jpg");
    if (jpg.isEmpty()) {
        probeWarn("TP_FACE_PROBE FAIL probe_face.jpg missing");
        emit probeFinished(false, QStringLiteral("probe_face.jpg missing"));
        return;
    }

    QImage src = QImage::fromData(jpg, "JPG");
    if (src.isNull() || src.width() < 8 || src.height() < 8) {
        probeWarn("TP_FACE_PROBE FAIL probe_face.jpg decode failed");
        emit probeFinished(false, QStringLiteral("probe_face.jpg decode failed"));
        return;
    }
    src = src.convertToFormat(QImage::Format_RGB888);

    try {
        auto yunetIn = yunet->GetInputTypeInfo(0).GetTensorTypeAndShapeInfo().GetShape();
        int inH = kYunetInput;
        int inW = kYunetInput;
        if (yunetIn.size() >= 4) {
            if (yunetIn[2] > 0) inH = static_cast<int>(yunetIn[2]);
            if (yunetIn[3] > 0) inW = static_cast<int>(yunetIn[3]);
        }

        float scale = 1.f;
        int padX = 0;
        int padY = 0;
        const QImage boxed = letterbox(src, inW, inH, &scale, &padX, &padY);
        std::vector<float> yunetBlob;
        fillNchwBgr(boxed, &yunetBlob);

        Ort::AllocatorWithDefaultOptions allocator;
        auto yunetInName = yunet->GetInputNameAllocated(0, allocator);
        const char *yunetInNames[] = {yunetInName.get()};
        const char *yunetOutNames[] = {
            "cls_8", "cls_16", "cls_32",
            "obj_8", "obj_16", "obj_32",
            "bbox_8", "bbox_16", "bbox_32",
            "kps_8", "kps_16", "kps_32"};

        Ort::MemoryInfo mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        const int64_t yunetShape[4] = {1, 3, inH, inW};
        Ort::Value yunetInput = Ort::Value::CreateTensor<float>(
            mem, yunetBlob.data(), yunetBlob.size(), yunetShape, 4);

        if (isInterruptionRequested()) return;

        auto yunetOuts = (*yunet).Run(Ort::RunOptions{nullptr}, yunetInNames, &yunetInput, 1,
                                     yunetOutNames, 12);
        if (yunetOuts.size() != 12) {
            probeWarn("TP_FACE_PROBE FAIL yunet output count");
            emit probeFinished(false, QStringLiteral("YuNet output count invalid"));
            return;
        }

        const std::vector<FaceBox> faces = decodeYunet(yunetOuts, inW, inH);
        {
            char line[80];
            std::snprintf(line, sizeof(line), "TP_FACE_PROBE yunet faces %d",
                          static_cast<int>(faces.size()));
            probeLog(line);
        }
        if (faces.empty()) {
            probeWarn("TP_FACE_PROBE FAIL YuNet found no face");
            emit probeFinished(false, QStringLiteral("YuNet found no face"));
            return;
        }

        if (isInterruptionRequested()) return;

        const FaceBox &best = faces.front();
        const float x0 = (best.x - static_cast<float>(padX)) / scale;
        const float y0 = (best.y - static_cast<float>(padY)) / scale;
        const float x1 = (best.x + best.w - static_cast<float>(padX)) / scale;
        const float y1 = (best.y + best.h - static_cast<float>(padY)) / scale;
        int cropX = std::max(0, static_cast<int>(std::floor(x0)));
        int cropY = std::max(0, static_cast<int>(std::floor(y0)));
        int cropX2 = std::min(src.width(), static_cast<int>(std::ceil(x1)));
        int cropY2 = std::min(src.height(), static_cast<int>(std::ceil(y1)));
        if (cropX2 - cropX < 4 || cropY2 - cropY < 4) {
            probeWarn("TP_FACE_PROBE FAIL YuNet face crop empty");
            emit probeFinished(false, QStringLiteral("YuNet face crop empty"));
            return;
        }

        const QImage face = src.copy(cropX, cropY, cropX2 - cropX, cropY2 - cropY)
                                .scaled(kSfaceEdge, kSfaceEdge, Qt::IgnoreAspectRatio,
                                        Qt::SmoothTransformation)
                                .convertToFormat(QImage::Format_RGB888);

        std::vector<float> sfaceBlob;
        fillNchwRgb(face, &sfaceBlob);
        auto sfaceInName = sface->GetInputNameAllocated(0, allocator);
        auto sfaceOutName = sface->GetOutputNameAllocated(0, allocator);
        const char *sfaceInNames[] = {sfaceInName.get()};
        const char *sfaceOutNames[] = {sfaceOutName.get()};
        const int64_t sfaceShape[4] = {1, 3, kSfaceEdge, kSfaceEdge};
        Ort::Value sfaceInput = Ort::Value::CreateTensor<float>(
            mem, sfaceBlob.data(), sfaceBlob.size(), sfaceShape, 4);

        if (isInterruptionRequested()) return;

        auto sfaceOuts = (*sface).Run(Ort::RunOptions{nullptr}, sfaceInNames, &sfaceInput, 1,
                                    sfaceOutNames, 1);
        if (sfaceOuts.empty()) {
            probeWarn("TP_FACE_PROBE FAIL SFace produced no output");
            emit probeFinished(false, QStringLiteral("SFace produced no output"));
            return;
        }

        const auto sfaceCount = static_cast<int>(tensorCount(sfaceOuts[0]));
        {
            char line[80];
            std::snprintf(line, sizeof(line), "TP_FACE_PROBE sface dim %d", sfaceCount);
            probeLog(line);
        }
        if (sfaceCount != kSfaceDim) {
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
