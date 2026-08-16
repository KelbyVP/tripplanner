#pragma once

#include "EnrollmentPhoto.h"
#include "FaceEmbedder.h"

#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QVector>

#include <cmath>
#include <cstring>

/// Global person signature: up to five L2-normalized 128-d vectors. Never averaged.
class FaceSignature
{
public:
    static constexpr int kDim = 128;
    static constexpr int kMaxVectors = 5;
    static constexpr int kMaxBytes = 4096;

    FaceSignature() = default;

    /// Reject every source type except EnrollmentPhoto. Capture media must not compile here.
    template<typename T>
    static FaceSignature compute(const T &) = delete;

    static FaceSignature compute(const QVector<EnrollmentPhoto> &photos, FaceEmbedder &embedder);

    bool isValid() const { return m_ok && !m_vectors.isEmpty(); }
    QString modelId() const { return m_model; }
    bool modelMatches(const QString &model) const;
    const QVector<QVector<float>> &vectors() const { return m_vectors; }
    QString error() const { return m_error; }

    float bestCosine(const QVector<float> &probe) const;
    bool match(const QVector<float> &probe, const QString &model, float *best) const;

    QByteArray serialize() const;
    static FaceSignature parse(const QByteArray &json);

    static QVector<float> l2Normalize(const QVector<float> &v);
    static float cosine(const QVector<float> &a, const QVector<float> &b);
    static QString encodeVector(const QVector<float> &v);
    static QVector<float> decodeVector(const QString &b64);

private:
    bool m_ok = false;
    QString m_model;
    QString m_error;
    QVector<QVector<float>> m_vectors;
};

inline bool FaceSignature::modelMatches(const QString &model) const
{
    return isValid() && !model.isEmpty() && model == m_model;
}

inline QVector<float> FaceSignature::l2Normalize(const QVector<float> &v)
{
    if (v.size() != kDim)
        return {};
    double sum = 0;
    for (float x : v)
        sum += static_cast<double>(x) * static_cast<double>(x);
    if (sum <= 0)
        return {};
    const float inv = static_cast<float>(1.0 / std::sqrt(sum));
    QVector<float> out = v;
    for (float &x : out)
        x *= inv;
    return out;
}

inline float FaceSignature::cosine(const QVector<float> &a, const QVector<float> &b)
{
    if (a.size() != kDim || b.size() != kDim)
        return 0.f;
    double sum = 0;
    for (int i = 0; i < kDim; ++i)
        sum += static_cast<double>(a.at(i)) * static_cast<double>(b.at(i));
    return static_cast<float>(sum);
}

inline QString FaceSignature::encodeVector(const QVector<float> &v)
{
    if (v.size() != kDim)
        return {};
    QByteArray raw(kDim * 4, '\0');
    auto *p = reinterpret_cast<uchar *>(raw.data());
    for (int i = 0; i < kDim; ++i) {
        quint32 bits = 0;
        const float f = v.at(i);
        std::memcpy(&bits, &f, 4);
        p[i * 4 + 0] = static_cast<uchar>(bits & 0xffu);
        p[i * 4 + 1] = static_cast<uchar>((bits >> 8) & 0xffu);
        p[i * 4 + 2] = static_cast<uchar>((bits >> 16) & 0xffu);
        p[i * 4 + 3] = static_cast<uchar>((bits >> 24) & 0xffu);
    }
    return QString::fromLatin1(raw.toBase64());
}

inline QVector<float> FaceSignature::decodeVector(const QString &b64)
{
    const QByteArray raw = QByteArray::fromBase64(b64.toLatin1());
    if (raw.size() != kDim * 4)
        return {};
    QVector<float> v(kDim);
    const auto *p = reinterpret_cast<const uchar *>(raw.constData());
    for (int i = 0; i < kDim; ++i) {
        const quint32 bits = static_cast<quint32>(p[i * 4 + 0])
            | (static_cast<quint32>(p[i * 4 + 1]) << 8)
            | (static_cast<quint32>(p[i * 4 + 2]) << 16)
            | (static_cast<quint32>(p[i * 4 + 3]) << 24);
        float f = 0.f;
        std::memcpy(&f, &bits, 4);
        v[i] = f;
    }
    return v;
}

inline FaceSignature FaceSignature::compute(const QVector<EnrollmentPhoto> &photos,
                                           FaceEmbedder &embedder)
{
    FaceSignature sig;
    if (photos.isEmpty() || photos.size() > kMaxVectors) {
        sig.m_error = QStringLiteral("photo count");
        return sig;
    }
    sig.m_model = embedder.modelId();
    for (const EnrollmentPhoto &photo : photos) {
        if (photo.image.isNull())
            continue;
        const QVector<float> n = l2Normalize(embedder.embed(photo.image));
        if (n.isEmpty())
            continue;
        sig.m_vectors.append(n);
    }
    sig.m_ok = !sig.m_vectors.isEmpty();
    return sig;
}

inline float FaceSignature::bestCosine(const QVector<float> &probe) const
{
    const QVector<float> n = l2Normalize(probe);
    if (!isValid() || n.isEmpty())
        return -1.f;
    float best = -1.f;
    for (const QVector<float> &v : m_vectors) {
        const float c = cosine(n, v);
        if (c > best)
            best = c;
    }
    return best;
}

inline bool FaceSignature::match(const QVector<float> &probe, const QString &model, float *best) const
{
    if (!best || !modelMatches(model))
        return false;
    *best = bestCosine(probe);
    return true;
}

inline QByteArray FaceSignature::serialize() const
{
    QJsonObject obj;
    obj.insert(QStringLiteral("model"), m_model);
    QJsonArray vecs;
    for (const QVector<float> &v : m_vectors)
        vecs.append(encodeVector(v));
    obj.insert(QStringLiteral("vectors"), vecs);
    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

inline FaceSignature FaceSignature::parse(const QByteArray &json)
{
    FaceSignature sig;
    if (json.isEmpty()) {
        sig.m_error = QStringLiteral("empty");
        return sig;
    }
    if (json.size() > kMaxBytes) {
        sig.m_error = QStringLiteral("over 4096");
        return sig;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject()) {
        sig.m_error = QStringLiteral("bad json");
        return sig;
    }
    const QJsonObject obj = doc.object();
    sig.m_model = obj.value(QStringLiteral("model")).toString();
    const QJsonArray vecs = obj.value(QStringLiteral("vectors")).toArray();
    if (vecs.size() < 1 || vecs.size() > kMaxVectors) {
        sig.m_error = QStringLiteral("vector count");
        return sig;
    }
    for (const QJsonValue &val : vecs) {
        const QVector<float> v = decodeVector(val.toString());
        if (v.size() != kDim) {
            sig.m_error = QStringLiteral("dim");
            sig.m_vectors.clear();
            return sig;
        }
        sig.m_vectors.append(v);
    }
    sig.m_ok = true;
    return sig;
}
