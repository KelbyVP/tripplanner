#include "vision-onnx/OnnxFaceBackend.h"
#include "vision-onnx/YunetDetector.h"
#include "vision-onnx/SfaceEmbedder.h"
#include "faces/UprightImage.h"
#include "faces/YunetDecode.h"
#include "vision-onnx/OnnxTaskRunner.h"
#include "vision-onnx/OrtRuntime.h"
#include "vision-onnx/OrtSession.h"

#include <QDir>
#include <QImage>
#include <QPainter>
#include <QTransform>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#ifdef TP_HAS_ORT
#include <onnxruntime_cxx_api.h>
#endif

namespace {
const char kYunet[] = "yunet.onnx";
const char kSface[] = "sface.onnx";

#ifdef TP_HAS_ORT

struct OrtFace {
    float x = 0;
    float y = 0;
    float w = 0;
    float h = 0;
    float score = 0;
    bool hasLandmarks = false;
    float rightEyeX = 0;
    float rightEyeY = 0;
    float leftEyeX = 0;
    float leftEyeY = 0;
    bool hasNose = false;
    float noseX = 0;
    float noseY = 0;
};

float iouOf(const OrtFace &a, const OrtFace &b)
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

const float *tensorData(const Ort::Value &v)
{
    return v.GetTensorData<float>();
}

size_t tensorCount(const Ort::Value &v)
{
    return static_cast<size_t>(v.GetTensorTypeAndShapeInfo().GetElementCount());
}

float packedAt(const float *data, size_t count, int idx, int ch, int channels)
{
    const size_t n = static_cast<size_t>(idx);
    const size_t c = static_cast<size_t>(ch);
    const size_t k = static_cast<size_t>(channels);
    const size_t packed = n * k + c;
    if (packed < count)
        return data[packed];
    const size_t chw = c * (count / k) + n;
    if (chw < count)
        return data[chw];
    return 0.f;
}

std::vector<OrtFace> decodeYunet(const std::vector<Ort::Value> &outs, int padW, int padH)
{
    const int strides[3] = {8, 16, 32};
    std::vector<OrtFace> faces;
    for (int i = 0; i < 3; ++i) {
        const int stride = strides[i];
        const int cols = padW / stride;
        const int rows = padH / stride;
        if (cols < 1 || rows < 1)
            continue;
        const float *cls = tensorData(outs[static_cast<size_t>(i)]);
        const float *obj = tensorData(outs[static_cast<size_t>(i + 3)]);
        const float *bbox = tensorData(outs[static_cast<size_t>(i + 6)]);
        const float *kps = tensorData(outs[static_cast<size_t>(i + 9)]);
        const size_t clsN = tensorCount(outs[static_cast<size_t>(i)]);
        const size_t objN = tensorCount(outs[static_cast<size_t>(i + 3)]);
        const size_t bboxN = tensorCount(outs[static_cast<size_t>(i + 6)]);
        const size_t kpsN = tensorCount(outs[static_cast<size_t>(i + 9)]);
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                const int idx = r * cols + c;
                if (static_cast<size_t>(idx) >= clsN || static_cast<size_t>(idx) >= objN)
                    continue;
                float clsScore = std::min(1.f, std::max(0.f, cls[idx]));
                float objScore = std::min(1.f, std::max(0.f, obj[idx]));
                const float score = std::sqrt(clsScore * objScore);
                if (!yunetScoreKeeps(score))
                    continue;
                const float cx = (static_cast<float>(c) + packedAt(bbox, bboxN, idx, 0, 4))
                    * static_cast<float>(stride);
                const float cy = (static_cast<float>(r) + packedAt(bbox, bboxN, idx, 1, 4))
                    * static_cast<float>(stride);
                const float bw = std::exp(packedAt(bbox, bboxN, idx, 2, 4))
                    * static_cast<float>(stride);
                const float bh = std::exp(packedAt(bbox, bboxN, idx, 3, 4))
                    * static_cast<float>(stride);
                OrtFace box;
                box.x = cx - bw * 0.5f;
                box.y = cy - bh * 0.5f;
                box.w = bw;
                box.h = bh;
                box.score = score;
                if (kps && kpsN >= static_cast<size_t>(rows * cols * 4)) {
                    box.hasLandmarks = true;
                    box.rightEyeX = (static_cast<float>(c) + packedAt(kps, kpsN, idx, 0, 10))
                        * static_cast<float>(stride);
                    box.rightEyeY = (static_cast<float>(r) + packedAt(kps, kpsN, idx, 1, 10))
                        * static_cast<float>(stride);
                    box.leftEyeX = (static_cast<float>(c) + packedAt(kps, kpsN, idx, 2, 10))
                        * static_cast<float>(stride);
                    box.leftEyeY = (static_cast<float>(r) + packedAt(kps, kpsN, idx, 3, 10))
                        * static_cast<float>(stride);
                    if (kpsN >= static_cast<size_t>(rows * cols * 6)) {
                        box.hasNose = true;
                        box.noseX = (static_cast<float>(c) + packedAt(kps, kpsN, idx, 4, 10))
                            * static_cast<float>(stride);
                        box.noseY = (static_cast<float>(r) + packedAt(kps, kpsN, idx, 5, 10))
                            * static_cast<float>(stride);
                    }
                }
                faces.push_back(box);
            }
        }
    }
    std::sort(faces.begin(), faces.end(),
              [](const OrtFace &a, const OrtFace &b) { return a.score > b.score; });
    std::vector<OrtFace> kept;
    std::vector<char> dead(faces.size(), 0);
    for (size_t i = 0; i < faces.size(); ++i) {
        if (dead[i])
            continue;
        kept.push_back(faces[i]);
        for (size_t j = i + 1; j < faces.size(); ++j) {
            if (!dead[j] && yunetNmsSuppresses(iouOf(faces[i], faces[j])))
                dead[j] = 1;
        }
    }
    return kept;
}

QImage letterbox(const QImage &src, int dstW, int dstH, float *scale, int *padX, int *padY)
{
    const float sx = static_cast<float>(dstW) / static_cast<float>(src.width());
    const float sy = static_cast<float>(dstH) / static_cast<float>(src.height());
    *scale = std::min(sx, sy);
    const int nw = std::max(1, static_cast<int>(std::lround(src.width() * *scale)));
    const int nh = std::max(1, static_cast<int>(std::lround(src.height() * *scale)));
    *padX = (dstW - nw) / 2;
    *padY = (dstH - nh) / 2;
    QImage canvas(dstW, dstH, QImage::Format_RGB888);
    canvas.fill(0);
    const QImage scaled = src.scaled(nw, nh, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                              .convertToFormat(QImage::Format_RGB888);
    for (int y = 0; y < nh; ++y) {
        const uchar *in = scaled.constScanLine(y);
        uchar *out = canvas.scanLine(*padY + y) + (*padX * 3);
        std::memcpy(out, in, static_cast<size_t>(nw * 3));
    }
    return canvas;
}

void fillNchw(const QImage &rgb, std::vector<float> *blob, bool bgr)
{
    const int w = rgb.width();
    const int h = rgb.height();
    const int hw = w * h;
    blob->assign(static_cast<size_t>(3 * hw), 0.f);
    for (int y = 0; y < h; ++y) {
        const uchar *line = rgb.constScanLine(y);
        for (int x = 0; x < w; ++x) {
            const int i = y * w + x;
            const int r = line[x * 3 + 0];
            const int g = line[x * 3 + 1];
            const int b = line[x * 3 + 2];
            (*blob)[static_cast<size_t>(0 * hw + i)] = float(bgr ? b : r);
            (*blob)[static_cast<size_t>(1 * hw + i)] = float(g);
            (*blob)[static_cast<size_t>(2 * hw + i)] = float(bgr ? r : b);
        }
    }
}



QImage decodeImage(const QByteArray &bytes)
{
    const QImage src = decodeUprightImage(bytes);
    if (src.isNull())
        return {};
    return src.convertToFormat(QImage::Format_RGB888);
}

QImage alignSfaceCrop(const QImage &src, const DetectedFace &face)
{
    if (face.hasLandmarks) {
        const double dx = double(face.leftEyeX) - double(face.rightEyeX);
        const double dy = double(face.leftEyeY) - double(face.rightEyeY);
        const double eyeDist = std::hypot(dx, dy);
        if (eyeDist >= 4.0) {
            constexpr double kTargetEyeDist = 35.2377;
            constexpr double kTargetMidX = 55.9132;
            constexpr double kTargetMidY = 51.5989;
            const double midX = 0.5 * (double(face.rightEyeX) + double(face.leftEyeX));
            const double midY = 0.5 * (double(face.rightEyeY) + double(face.leftEyeY));
            double scale = kTargetEyeDist / eyeDist;
            if (face.hasNose) {
                const double noseVecX = double(face.noseX) - midX;
                const double noseVecY = double(face.noseY) - midY;
                const double noseDist = std::hypot(noseVecX, noseVecY);
                if (noseDist >= 2.0) {
                    constexpr double kTargetNoseDrop = 20.1377;
                    scale = 0.75 * scale + 0.25 * (kTargetNoseDrop / noseDist);
                }
            }
            const double angleDeg = -std::atan2(dy, dx) * (180.0 / 3.14159265358979323846);
            QImage aligned(kSfaceEdge, kSfaceEdge, QImage::Format_RGB888);
            aligned.fill(0);
            QPainter painter(&aligned);
            painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
            QTransform xform;
            xform.translate(kTargetMidX, kTargetMidY);
            xform.rotate(angleDeg);
            xform.scale(scale, scale);
            xform.translate(-midX, -midY);
            painter.setTransform(xform);
            painter.drawImage(0, 0, src);
            painter.end();
            return aligned;
        }
    }
    const float cx = face.x + face.w * 0.5f;
    const float cy = face.y + face.h * 0.5f;
    const float side = std::max(face.w, face.h);
    const int x0 = std::max(0, static_cast<int>(std::floor(cx - side * 0.5f)));
    const int y0 = std::max(0, static_cast<int>(std::floor(cy - side * 0.5f)));
    const int x1 = std::min(src.width(), static_cast<int>(std::ceil(cx + side * 0.5f)));
    const int y1 = std::min(src.height(), static_cast<int>(std::ceil(cy + side * 0.5f)));
    if (x1 - x0 < 4 || y1 - y0 < 4)
        return {};
    float scale = 1.f;
    int padX = 0;
    int padY = 0;
    return letterbox(src.copy(x0, y0, x1 - x0, y1 - y0), kSfaceEdge, kSfaceEdge,
                     &scale, &padX, &padY);
}

#endif
} // namespace

OnnxFaceBackend::OnnxFaceBackend(const QString &modelDir)
    : m_yunet(QDir(modelDir).filePath(QLatin1String(kYunet)))
    , m_sface(QDir(modelDir).filePath(QLatin1String(kSface)))
{
}

OnnxFaceBackend::~OnnxFaceBackend()
{
    if (m_state)
        m_state->cancelled->store(true, std::memory_order_release);
}

YunetDetector::YunetDetector(const QString &modelPath)
    : m_model(modelPath)
{
}

bool YunetDetector::ready() const
{
#ifdef TP_HAS_ORT
    return static_cast<bool>(OrtRuntime::instance().sessionFor(m_model));
#else
    return false;
#endif
}

SfaceEmbedder::SfaceEmbedder(const QString &modelPath)
    : m_model(modelPath)
{
}

bool SfaceEmbedder::ready() const
{
#ifdef TP_HAS_ORT
    return static_cast<bool>(OrtRuntime::instance().sessionFor(m_model));
#else
    return false;
#endif
}

QVector<DetectedFace> YunetDetector::detect(const QByteArray &image) const
{
#ifdef TP_HAS_ORT
    std::shared_ptr<Ort::Session> yunet = OrtRuntime::instance().sessionFor(m_model);
    if (!yunet)
        return {};
    const QImage src = decodeImage(image);
    if (src.isNull() || src.width() < 8 || src.height() < 8)
        return {};
    try {
        auto shape = yunet->GetInputTypeInfo(0).GetTensorTypeAndShapeInfo().GetShape();
        int inH = kYunetInput;
        int inW = kYunetInput;
        if (shape.size() >= 4) {
            if (shape[2] > 0)
                inH = static_cast<int>(shape[2]);
            if (shape[3] > 0)
                inW = static_cast<int>(shape[3]);
        }
        float scale = 1.f;
        int padX = 0;
        int padY = 0;
        const QImage boxed = letterbox(src, inW, inH, &scale, &padX, &padY);
        std::vector<float> blob;
        fillNchw(boxed, &blob, true);
        Ort::AllocatorWithDefaultOptions allocator;
        auto inName = yunet->GetInputNameAllocated(0, allocator);
        const char *inNames[] = {inName.get()};
        const char *outNames[] = {
            "cls_8", "cls_16", "cls_32",
            "obj_8", "obj_16", "obj_32",
            "bbox_8", "bbox_16", "bbox_32",
            "kps_8", "kps_16", "kps_32"};
        Ort::MemoryInfo mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        const int64_t yunetShape[4] = {1, 3, inH, inW};
        Ort::Value input = Ort::Value::CreateTensor<float>(
            mem, blob.data(), blob.size(), yunetShape, 4);
        auto outs = (*yunet).Run(Ort::RunOptions{nullptr}, inNames, &input, 1, outNames, 12);
        if (outs.size() != 12)
            return {};
        const std::vector<OrtFace> raw = decodeYunet(outs, inW, inH);
        QVector<DetectedFace> faces;
        for (const OrtFace &box : raw) {
            DetectedFace d;
            d.x = (box.x - static_cast<float>(padX)) / scale;
            d.y = (box.y - static_cast<float>(padY)) / scale;
            d.w = box.w / scale;
            d.h = box.h / scale;
            d.score = box.score;
            if (box.hasLandmarks) {
                d.hasLandmarks = true;
                d.rightEyeX = (box.rightEyeX - static_cast<float>(padX)) / scale;
                d.rightEyeY = (box.rightEyeY - static_cast<float>(padY)) / scale;
                d.leftEyeX = (box.leftEyeX - static_cast<float>(padX)) / scale;
                d.leftEyeY = (box.leftEyeY - static_cast<float>(padY)) / scale;
                if (box.hasNose) {
                    d.hasNose = true;
                    d.noseX = (box.noseX - static_cast<float>(padX)) / scale;
                    d.noseY = (box.noseY - static_cast<float>(padY)) / scale;
                }
            }
            faces.append(d);
        }
        return faces;
    } catch (const Ort::Exception &) {
        return {};
    }
#else
    Q_UNUSED(image);
    return {};
#endif
}

QVector<float> SfaceEmbedder::embed(const QByteArray &image, const DetectedFace &face) const
{
#ifdef TP_HAS_ORT
    std::shared_ptr<Ort::Session> sface = OrtRuntime::instance().sessionFor(m_model);
    if (!sface)
        return {};
    const QImage src = decodeImage(image);
    if (src.isNull())
        return {};
    const QImage crop = alignSfaceCrop(src, face);
    if (crop.isNull())
        return {};
    try {
        std::vector<float> blob;
        // sface.onnx (OpenCV Zoo SFace) expects BGR channel ordering.
        fillNchw(crop, &blob, true);
        Ort::AllocatorWithDefaultOptions allocator;
        auto inName = sface->GetInputNameAllocated(0, allocator);
        auto outName = sface->GetOutputNameAllocated(0, allocator);
        const char *inNames[] = {inName.get()};
        const char *outNames[] = {outName.get()};
        Ort::MemoryInfo mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        const int64_t sfaceShape[4] = {1, 3, kSfaceEdge, kSfaceEdge};
        Ort::Value input = Ort::Value::CreateTensor<float>(
            mem, blob.data(), blob.size(), sfaceShape, 4);
        auto outs = (*sface).Run(Ort::RunOptions{nullptr}, inNames, &input, 1, outNames, 1);
        if (outs.empty())
            return {};
        const int n = static_cast<int>(tensorCount(outs[0]));
        if (n != kSfaceDim)
            return {};
        const float *data = tensorData(outs[0]);
        QVector<float> embedding(kSfaceDim);
        for (int i = 0; i < kSfaceDim; ++i)
            embedding[i] = data[i];
        return embedding;
    } catch (const Ort::Exception &) {
        return {};
    }
#else
    Q_UNUSED(image);
    Q_UNUSED(face);
    return {};
#endif
}

QVector<DetectedFace> OnnxFaceBackend::detect(const QByteArray &image)
{
    // YuNet's Run() leaves the calling/UI thread with the rest of the model
    // work. No `this` access happens on the worker: the model path is copied
    // and the cancellation token keeps the state alive past a destroyed
    // backend. The semaphore wait keeps C7's no-nested-event-loop rule.
    const std::shared_ptr<SharedState> state = m_state;
    const QString modelPath = m_yunet;
    QVector<DetectedFace> result;
    OnnxTaskRunner::runAndWait(state->cancelled, [&]() {
        if (OnnxTaskRunner::isCancelled(state->cancelled))
            return;
        result = YunetDetector(modelPath).detect(image);
    });
    return result;
}

QVector<float> OnnxFaceBackend::embed(const QByteArray &image, const DetectedFace &face)
{
    const std::shared_ptr<SharedState> state = m_state;
    const QString modelPath = m_sface;
    QVector<float> result;
    OnnxTaskRunner::runAndWait(state->cancelled, [&]() {
        if (OnnxTaskRunner::isCancelled(state->cancelled))
            return;
        result = SfaceEmbedder(modelPath).embed(image, face);
    });
    return result;
}
