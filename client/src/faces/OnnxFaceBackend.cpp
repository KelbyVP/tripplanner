// App-only YuNet + SFace. Tests never link this file.
#include "OnnxFaceBackend.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dlfcn.h>
#ifdef __ANDROID__
#include <android/log.h>
#endif
#endif

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

#include <QByteArray>
#include <QFile>
#include <QImage>
#include <QString>
#include <QtGlobal>

#ifndef ORT_API_MANUAL_INIT
#define ORT_API_MANUAL_INIT
#endif
#include <onnxruntime_cxx_api.h>

namespace {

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

float iouOf(const DetectedFace &a, const DetectedFace &b)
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

void fillNchwBgr(const QImage &rgb, std::vector<float> *blob)
{
    const int w = rgb.width();
    const int h = rgb.height();
    const int hw = w * h;
    blob->assign(static_cast<size_t>(3 * hw), 0.f);
    for (int y = 0; y < h; ++y) {
        const uchar *line = rgb.constScanLine(y);
        for (int x = 0; x < w; ++x) {
            const int i = y * w + x;
            (*blob)[static_cast<size_t>(0 * hw + i)] = line[x * 3 + 2];
            (*blob)[static_cast<size_t>(1 * hw + i)] = line[x * 3 + 1];
            (*blob)[static_cast<size_t>(2 * hw + i)] = line[x * 3 + 0];
        }
    }
}

void fillNchwRgb(const QImage &rgb, std::vector<float> *blob)
{
    const int w = rgb.width();
    const int h = rgb.height();
    const int hw = w * h;
    blob->assign(static_cast<size_t>(3 * hw), 0.f);
    for (int y = 0; y < h; ++y) {
        const uchar *line = rgb.constScanLine(y);
        for (int x = 0; x < w; ++x) {
            const int i = y * w + x;
            (*blob)[static_cast<size_t>(0 * hw + i)] = line[x * 3 + 0];
            (*blob)[static_cast<size_t>(1 * hw + i)] = line[x * 3 + 1];
            (*blob)[static_cast<size_t>(2 * hw + i)] = line[x * 3 + 2];
        }
    }
}

bool ensureOrt()
{
    static bool ready = false;
    if (ready)
        return true;
#ifdef _WIN32
    HMODULE lib = LoadLibraryW(L"onnxruntime.dll");
    if (!lib)
        return false;
    using GetApiBaseFn = const OrtApiBase *(*)();
    auto getApiBase = reinterpret_cast<GetApiBaseFn>(GetProcAddress(lib, "OrtGetApiBase"));
#else
    void *lib = dlopen("libonnxruntime.so", RTLD_NOW);
    if (!lib)
        return false;
    using GetApiBaseFn = const OrtApiBase *(*)();
    auto getApiBase = reinterpret_cast<GetApiBaseFn>(dlsym(lib, "OrtGetApiBase"));
#endif
    if (!getApiBase)
        return false;
    const OrtApiBase *base = getApiBase();
    if (!base || !base->GetApi)
        return false;
    const OrtApi *api = base->GetApi(ORT_API_VERSION);
    if (!api)
        return false;
    Ort::InitApi(api);
    ready = true;
    return true;
}

QByteArray readAll(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return f.readAll();
}

std::vector<DetectedFace> decodeYunet(const std::vector<Ort::Value> &outs, int padW, int padH)
{
    const int strides[3] = {8, 16, 32};
    std::vector<DetectedFace> faces;
    for (int i = 0; i < 3; ++i) {
        const int stride = strides[i];
        const int cols = padW / stride;
        const int rows = padH / stride;
        if (cols < 1 || rows < 1)
            continue;
        const float *cls = tensorData(outs[static_cast<size_t>(i)]);
        const float *obj = tensorData(outs[static_cast<size_t>(i + 3)]);
        const float *bbox = tensorData(outs[static_cast<size_t>(i + 6)]);
        const size_t clsN = tensorCount(outs[static_cast<size_t>(i)]);
        const size_t objN = tensorCount(outs[static_cast<size_t>(i + 3)]);
        const size_t bboxN = tensorCount(outs[static_cast<size_t>(i + 6)]);
        for (int r = 0; r < rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                const int idx = r * cols + c;
                if (static_cast<size_t>(idx) >= clsN || static_cast<size_t>(idx) >= objN)
                    continue;
                float clsScore = std::min(1.f, std::max(0.f, cls[idx]));
                float objScore = std::min(1.f, std::max(0.f, obj[idx]));
                const float score = std::sqrt(clsScore * objScore);
                if (score < 0.6f)
                    continue;
                const float cx = (static_cast<float>(c) + packedAt(bbox, bboxN, idx, 0, 4))
                    * static_cast<float>(stride);
                const float cy = (static_cast<float>(r) + packedAt(bbox, bboxN, idx, 1, 4))
                    * static_cast<float>(stride);
                const float bw = std::exp(packedAt(bbox, bboxN, idx, 2, 4))
                    * static_cast<float>(stride);
                const float bh = std::exp(packedAt(bbox, bboxN, idx, 3, 4))
                    * static_cast<float>(stride);
                DetectedFace box;
                box.x = cx - bw * 0.5f;
                box.y = cy - bh * 0.5f;
                box.w = bw;
                box.h = bh;
                box.score = score;
                faces.push_back(box);
            }
        }
    }
    std::sort(faces.begin(), faces.end(),
              [](const DetectedFace &a, const DetectedFace &b) { return a.score > b.score; });
    std::vector<DetectedFace> kept;
    std::vector<char> dead(faces.size(), 0);
    for (size_t i = 0; i < faces.size(); ++i) {
        if (dead[i])
            continue;
        kept.push_back(faces[i]);
        for (size_t j = i + 1; j < faces.size(); ++j) {
            if (!dead[j] && iouOf(faces[i], faces[j]) > 0.3f)
                dead[j] = 1;
        }
    }
    return kept;
}

class OnnxFaceDetector final : public FaceDetector
{
public:
    explicit OnnxFaceDetector(const QByteArray &yunetBytes)
        : m_ok(false)
    {
        if (!ensureOrt() || yunetBytes.isEmpty())
            return;
        try {
            m_env = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "tp-faces");
            Ort::SessionOptions opts;
            opts.SetIntraOpNumThreads(1);
            opts.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_BASIC);
            m_session = std::make_unique<Ort::Session>(
                *m_env, yunetBytes.constData(), static_cast<size_t>(yunetBytes.size()), opts);
            m_ok = true;
        } catch (const Ort::Exception &) {
            m_ok = false;
        }
    }

    QVector<DetectedFace> detect(const QImage &image) override
    {
        QVector<DetectedFace> out;
        if (!m_ok || image.isNull() || !m_session)
            return out;
        QImage src = image.convertToFormat(QImage::Format_RGB888);
        if (src.width() < 8 || src.height() < 8)
            return out;
        try {
            auto shape = m_session->GetInputTypeInfo(0).GetTensorTypeAndShapeInfo().GetShape();
            int inH = 320;
            int inW = 320;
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
            fillNchwBgr(boxed, &blob);
            Ort::AllocatorWithDefaultOptions allocator;
            auto inName = m_session->GetInputNameAllocated(0, allocator);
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
            auto outs = m_session->Run(Ort::RunOptions{nullptr}, inNames, &input, 1, outNames, 12);
            if (outs.size() != 12)
                return out;
            const std::vector<DetectedFace> faces = decodeYunet(outs, inW, inH);
            for (DetectedFace box : faces) {
                box.x = (box.x - static_cast<float>(padX)) / scale;
                box.y = (box.y - static_cast<float>(padY)) / scale;
                box.w = box.w / scale;
                box.h = box.h / scale;
                out.append(box);
            }
        } catch (const Ort::Exception &) {
            return {};
        }
        return out;
    }

private:
    bool m_ok = false;
    std::unique_ptr<Ort::Env> m_env;
    std::unique_ptr<Ort::Session> m_session;
};

class OnnxFaceEmbedder final : public FaceEmbedder
{
public:
    explicit OnnxFaceEmbedder(const QByteArray &sfaceBytes)
        : m_ok(false)
    {
        if (!ensureOrt() || sfaceBytes.isEmpty())
            return;
        try {
            m_env = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "tp-sface");
            Ort::SessionOptions opts;
            opts.SetIntraOpNumThreads(1);
            opts.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_BASIC);
            m_session = std::make_unique<Ort::Session>(
                *m_env, sfaceBytes.constData(), static_cast<size_t>(sfaceBytes.size()), opts);
            m_ok = true;
        } catch (const Ort::Exception &) {
            m_ok = false;
        }
    }

    QString modelId() const override { return QStringLiteral("sface"); }

    QVector<float> embed(const QImage &faceCrop) override
    {
        if (!m_ok || faceCrop.isNull() || !m_session)
            return {};
        try {
            const QImage face = faceCrop.scaled(112, 112, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                                    .convertToFormat(QImage::Format_RGB888);
            std::vector<float> blob;
            fillNchwRgb(face, &blob);
            Ort::AllocatorWithDefaultOptions allocator;
            auto inName = m_session->GetInputNameAllocated(0, allocator);
            auto outName = m_session->GetOutputNameAllocated(0, allocator);
            const char *inNames[] = {inName.get()};
            const char *outNames[] = {outName.get()};
            Ort::MemoryInfo mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
            const int64_t shape[4] = {1, 3, 112, 112};
            Ort::Value input = Ort::Value::CreateTensor<float>(
                mem, blob.data(), blob.size(), shape, 4);
            auto outs = m_session->Run(Ort::RunOptions{nullptr}, inNames, &input, 1, outNames, 1);
            if (outs.empty())
                return {};
            const float *data = tensorData(outs[0]);
            const int n = static_cast<int>(tensorCount(outs[0]));
            if (n != 128)
                return {};
            QVector<float> v(128);
            for (int i = 0; i < 128; ++i)
                v[i] = data[i];
            return v;
        } catch (const Ort::Exception &) {
            return {};
        }
    }

private:
    bool m_ok = false;
    std::unique_ptr<Ort::Env> m_env;
    std::unique_ptr<Ort::Session> m_session;
};

} // namespace

FaceDetector *tpMakeOnnxFaceDetector(const QString &yunetPath)
{
    return new OnnxFaceDetector(readAll(yunetPath));
}

FaceEmbedder *tpMakeOnnxFaceEmbedder(const QString &sfacePath)
{
    return new OnnxFaceEmbedder(readAll(sfacePath));
}
