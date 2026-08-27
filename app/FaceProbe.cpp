// Device-only arm64 probe. Windows ctest must not link this file.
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
#include <QDirIterator>
#include <QFile>
#include <QImage>
#include <QtGlobal>

#define ORT_API_MANUAL_INIT
#include <onnxruntime_cxx_api.h>

void tpRunFaceProbe();

namespace {

void failClosed(const char *msg)
{
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_ERROR, "TP_FACE_PROBE", "FAIL %s", msg);
#endif
    qFatal("TP_FACE_PROBE FAIL %s", msg);
}

void probeLog(const char *line)
{
#ifdef __ANDROID__
    __android_log_print(ANDROID_LOG_INFO, "TP_FACE_PROBE", "%s", line);
#endif
    qInfo("%s", line);
}

QByteArray loadAsset(const char *suffix)
{
    QDirIterator it(QStringLiteral(":/"), QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        if (!path.endsWith(QLatin1String(suffix)))
            continue;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly))
            failClosed("asset unreadable");
        return f.readAll();
    }
    failClosed("asset missing");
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

const float *tensorData(const Ort::Value &v)
{
    return v.GetTensorData<float>();
}

size_t tensorCount(const Ort::Value &v)
{
    return static_cast<size_t>(v.GetTensorTypeAndShapeInfo().GetElementCount());
}

// cls/obj: one score per spatial cell. bbox: 4 values. kps: 10 values.
// Packed last-dim [N,K] and channel-first [K,H,W] both occur.
float packedAt(const float *data, size_t count, int idx, int ch, int channels)
{
    const size_t n = static_cast<size_t>(idx);
    const size_t c = static_cast<size_t>(ch);
    const size_t k = static_cast<size_t>(channels);
    const size_t packed = n * k + c;
    if (packed < count)
        return data[packed];
    // Channel-first fallback: [C, N]
    const size_t chw = c * (count / k) + n;
    if (chw < count)
        return data[chw];
    return 0.f;
}

std::vector<FaceBox> decodeYunet(const std::vector<Ort::Value> &outs, int padW, int padH)
{
    // outs: cls_8, cls_16, cls_32, obj_8, obj_16, obj_32,
    //       bbox_8, bbox_16, bbox_32, kps_8, kps_16, kps_32
    const int strides[3] = {8, 16, 32};
    std::vector<FaceBox> faces;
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
                float clsScore = cls[idx];
                float objScore = obj[idx];
                clsScore = std::min(1.f, std::max(0.f, clsScore));
                objScore = std::min(1.f, std::max(0.f, objScore));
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
                FaceBox box;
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
              [](const FaceBox &a, const FaceBox &b) { return a.score > b.score; });
    std::vector<FaceBox> kept;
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

} // namespace

void tpRunFaceProbe()
{
    probeLog("TP_FACE_PROBE qt loaded");

    void *lib = dlopen("libonnxruntime.so", RTLD_NOW);
    if (!lib)
        failClosed("dlopen libonnxruntime.so");
    using GetApiBaseFn = const OrtApiBase *(*)();
    auto getApiBase = reinterpret_cast<GetApiBaseFn>(dlsym(lib, "OrtGetApiBase"));
    if (!getApiBase)
        failClosed("OrtGetApiBase");
    const OrtApiBase *base = getApiBase();
    if (!base || !base->GetApi || !base->GetVersionString)
        failClosed("OrtApiBase");
    const OrtApi *api = base->GetApi(ORT_API_VERSION);
    if (!api)
        failClosed("OrtApi");
    Ort::InitApi(api);

    const char *ver = base->GetVersionString();
    if (!ver || !ver[0])
        failClosed("onnxruntime version empty");
    {
        char line[160];
        std::snprintf(line, sizeof(line), "TP_FACE_PROBE onnxruntime %s", ver);
        probeLog(line);
    }

    const QByteArray yunetBytes = loadAsset("yunet.onnx");
    const QByteArray sfaceBytes = loadAsset("sface.onnx");
    const QByteArray ocecBytes = loadAsset("ocec.onnx");
    const QByteArray jpg = loadAsset("probe_face.jpg");

    try {
    Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "tp-face-probe");
    Ort::SessionOptions opts;
    opts.SetIntraOpNumThreads(1);
    opts.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_BASIC);

    Ort::Session yunet(env, yunetBytes.constData(), static_cast<size_t>(yunetBytes.size()), opts);
    Ort::Session sface(env, sfaceBytes.constData(), static_cast<size_t>(sfaceBytes.size()), opts);
    Ort::Session ocec(env, ocecBytes.constData(), static_cast<size_t>(ocecBytes.size()), opts);
    (void)ocec; // OCEC: create the session only. Do not run inference.

    QImage src = QImage::fromData(jpg, "JPG");
    if (src.isNull())
        failClosed("probe_face.jpg decode");
    src = src.convertToFormat(QImage::Format_RGB888);
    if (src.width() < 8 || src.height() < 8)
        failClosed("probe_face.jpg too small");

    auto yunetIn = yunet.GetInputTypeInfo(0).GetTensorTypeAndShapeInfo().GetShape();
    int inH = 320;
    int inW = 320;
    if (yunetIn.size() >= 4) {
        if (yunetIn[2] > 0)
            inH = static_cast<int>(yunetIn[2]);
        if (yunetIn[3] > 0)
            inW = static_cast<int>(yunetIn[3]);
    }

    float scale = 1.f;
    int padX = 0;
    int padY = 0;
    const QImage boxed = letterbox(src, inW, inH, &scale, &padX, &padY);
    std::vector<float> yunetBlob;
    fillNchwBgr(boxed, &yunetBlob);

    Ort::AllocatorWithDefaultOptions allocator;
    auto yunetInName = yunet.GetInputNameAllocated(0, allocator);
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

    auto yunetOuts = yunet.Run(Ort::RunOptions{nullptr}, yunetInNames, &yunetInput, 1,
                               yunetOutNames, 12);
    if (yunetOuts.size() != 12)
        failClosed("yunet output count");

    const std::vector<FaceBox> faces = decodeYunet(yunetOuts, inW, inH);
    {
        char line[80];
        std::snprintf(line, sizeof(line), "TP_FACE_PROBE yunet faces %d",
                      static_cast<int>(faces.size()));
        probeLog(line);
    }
    if (faces.empty())
        failClosed("YuNet found no face");

    const FaceBox &best = faces.front();
    const float x0 = (best.x - static_cast<float>(padX)) / scale;
    const float y0 = (best.y - static_cast<float>(padY)) / scale;
    const float x1 = (best.x + best.w - static_cast<float>(padX)) / scale;
    const float y1 = (best.y + best.h - static_cast<float>(padY)) / scale;
    int cropX = std::max(0, static_cast<int>(std::floor(x0)));
    int cropY = std::max(0, static_cast<int>(std::floor(y0)));
    int cropX2 = std::min(src.width(), static_cast<int>(std::ceil(x1)));
    int cropY2 = std::min(src.height(), static_cast<int>(std::ceil(y1)));
    if (cropX2 - cropX < 4 || cropY2 - cropY < 4)
        failClosed("YuNet face crop empty");
    const QImage face = src.copy(cropX, cropY, cropX2 - cropX, cropY2 - cropY)
                            .scaled(112, 112, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                            .convertToFormat(QImage::Format_RGB888);

    std::vector<float> sfaceBlob;
    fillNchwRgb(face, &sfaceBlob);
    auto sfaceInName = sface.GetInputNameAllocated(0, allocator);
    auto sfaceOutName = sface.GetOutputNameAllocated(0, allocator);
    const char *sfaceInNames[] = {sfaceInName.get()};
    const char *sfaceOutNames[] = {sfaceOutName.get()};
    const int64_t sfaceShape[4] = {1, 3, 112, 112};
    Ort::Value sfaceInput = Ort::Value::CreateTensor<float>(
        mem, sfaceBlob.data(), sfaceBlob.size(), sfaceShape, 4);
    auto sfaceOuts = sface.Run(Ort::RunOptions{nullptr}, sfaceInNames, &sfaceInput, 1,
                               sfaceOutNames, 1);
    if (sfaceOuts.empty())
        failClosed("SFace produced no output");
    const auto sfaceCount = static_cast<int>(tensorCount(sfaceOuts[0]));
    {
        char line[80];
        std::snprintf(line, sizeof(line), "TP_FACE_PROBE sface dim %d", sfaceCount);
        probeLog(line);
    }
    if (sfaceCount != 128)
        failClosed("SFace dim is not 128");
    } catch (const Ort::Exception &ex) {
        failClosed(ex.what());
    }
}
