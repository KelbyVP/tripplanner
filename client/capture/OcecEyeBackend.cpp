#include "capture/OcecEyeBackend.h"

#include "faces/OrtSession.h"

#include <QDir>
#include <QImage>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#ifdef TP_HAS_ORT
#include <onnxruntime_cxx_api.h>
#endif

namespace {
const char kOcec[] = "ocec.onnx";

#ifdef TP_HAS_ORT

struct Session {
    Ort::Env env;
    Ort::Session ocec;
    Session(const QByteArray &bytes)
        : env(ORT_LOGGING_LEVEL_WARNING, "tp-ocec")
        , ocec(env, bytes.constData(), static_cast<size_t>(bytes.size()), ortSessionOpts())
    {
    }
};

Session *sessionFor(const QString &path)
{
    static Session *s = nullptr;
    static bool tried = false;
    if (tried)
        return s;
    tried = true;
    if (!ortEnsure())
        return nullptr;
    const QByteArray bytes = ortLoadModelBytes(path, kOcec);
    if (bytes.isEmpty())
        return nullptr;
    try {
        s = new Session(bytes);
    } catch (const Ort::Exception &) {
        s = nullptr;
    }
    return s;
}

QImage decodeCrop(const QByteArray &bytes)
{
    QImage src = QImage::fromData(bytes);
    if (src.isNull())
        return {};
    return src.convertToFormat(QImage::Format_RGB888);
}

#endif
} // namespace

OcecEyeBackend::OcecEyeBackend(const QString &modelDir)
    : m_path(QDir(modelDir).filePath(QLatin1String(kOcec)))
{
}

QString OcecEyeBackend::modelFileName() const
{
    return modelFileNameStatic();
}

QString OcecEyeBackend::modelFileNameStatic()
{
    return QString::fromLatin1(kOcec);
}

bool OcecEyeBackend::isClosed(const QByteArray &crop) const
{
#ifdef TP_HAS_ORT
    Session *s = sessionFor(m_path);
    if (!s)
        return false;
    const QImage src = decodeCrop(crop);
    if (src.isNull())
        return false;
    try {
        auto info = s->ocec.GetInputTypeInfo(0).GetTensorTypeAndShapeInfo();
        auto shape = info.GetShape();
        int inH = 24;
        int inW = 24;
        int inC = 1;
        if (shape.size() >= 4) {
            if (shape[1] == 1 || shape[1] == 3)
                inC = static_cast<int>(shape[1]);
            if (shape[2] > 0)
                inH = static_cast<int>(shape[2]);
            if (shape[3] > 0)
                inW = static_cast<int>(shape[3]);
        }
        const QImage scaled = src.scaled(inW, inH, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                                  .convertToFormat(QImage::Format_RGB888);
        std::vector<float> blob(static_cast<size_t>(inC * inH * inW), 0.f);
        for (int y = 0; y < inH; ++y) {
            const uchar *line = scaled.constScanLine(y);
            for (int x = 0; x < inW; ++x) {
                const int i = y * inW + x;
                const float r = float(line[x * 3 + 0]);
                const float g = float(line[x * 3 + 1]);
                const float b = float(line[x * 3 + 2]);
                if (inC == 1) {
                    blob[static_cast<size_t>(i)] = (0.299f * r + 0.587f * g + 0.114f * b) / 255.f;
                } else {
                    blob[static_cast<size_t>(0 * inH * inW + i)] = r / 255.f;
                    blob[static_cast<size_t>(1 * inH * inW + i)] = g / 255.f;
                    blob[static_cast<size_t>(2 * inH * inW + i)] = b / 255.f;
                }
            }
        }
        Ort::AllocatorWithDefaultOptions allocator;
        auto inName = s->ocec.GetInputNameAllocated(0, allocator);
        auto outName = s->ocec.GetOutputNameAllocated(0, allocator);
        const char *inNames[] = {inName.get()};
        const char *outNames[] = {outName.get()};
        Ort::MemoryInfo mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
        const int64_t inShape[4] = {1, inC, inH, inW};
        Ort::Value input = Ort::Value::CreateTensor<float>(
            mem, blob.data(), blob.size(), inShape, 4);
        auto outs = s->ocec.Run(Ort::RunOptions{nullptr}, inNames, &input, 1, outNames, 1);
        if (outs.empty())
            return false;
        // The model's one output tensor is named prob_open, so a high value means the eye
        // is OPEN and closed is the complement. This tested the value the other way, so it
        // returned the probability of an open eye from a method named isClosed(): stage 1 demoted
        // every open-eyed frame and promoted the blinks, the inverse of K41. W1 confirmed
        // the polarity against the shipped probe face, whose open eyes score 0.82 and 0.98.
        const float *data = outs[0].GetTensorData<float>();
        return data && data[0] <= 0.5f;
    } catch (const Ort::Exception &) {
        return false;
    }
#else
    Q_UNUSED(crop);
    return false;
#endif
}
