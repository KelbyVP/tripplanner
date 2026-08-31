#pragma once

#include "faces/EnrollmentPhoto.h"

#include <QByteArray>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QVector>

#include <cmath>
#include <cstring>

struct CaptureRecord;

struct FaceMatchResult {
    bool ok{false};
    float cosine{-1.f};
};

/// Up to five L2-normalized 128-float vectors. Never averaged. Best cosine wins.
class FaceSignature
{
public:
    static FaceSignature compute(const EnrollmentPhoto &photo);
    static FaceSignature compute(const QVector<EnrollmentPhoto> &photos);
    static FaceSignature compute(const CaptureMedia &) = delete;
    static FaceSignature compute(const CaptureRecord &) = delete;

    QByteArray toJson() const;
    static FaceSignature fromJson(const QByteArray &json);

    int vectorCount() const { return m_vectors.size(); }
    QString model() const { return m_model; }
    void setModel(const QString &model) { m_model = model; }

    FaceMatchResult match(const QVector<float> &probe, const QString &probeModel) const;
    float bestCosine(const QVector<float> &probe) const;

    static QVector<float> l2Normalize(const QVector<float> &in);
    static float cosine(const QVector<float> &a, const QVector<float> &b);
    static QString packVector(const QVector<float> &v);
    static QVector<float> unpackVector(const QString &b64);

private:
    QString m_model;
    QVector<QVector<float>> m_vectors;
};

inline QVector<float> FaceSignature::l2Normalize(const QVector<float> &in)
{
    float n2 = 0;
    for (float x : in)
        n2 += x * x;
    const float n = std::sqrt(n2);
    if (n <= 0.f)
        return in;
    QVector<float> out = in;
    for (float &x : out)
        x /= n;
    return out;
}

inline float FaceSignature::cosine(const QVector<float> &a, const QVector<float> &b)
{
    const int n = qMin(a.size(), b.size());
    if (n <= 0)
        return -1.f;
    float dot = 0;
    for (int i = 0; i < n; ++i)
        dot += a.at(i) * b.at(i);
    return dot;
}

inline QString FaceSignature::packVector(const QVector<float> &v)
{
    QByteArray raw;
    raw.resize(v.size() * int(sizeof(float)));
    for (int i = 0; i < v.size(); ++i) {
        const float x = v.at(i);
        std::memcpy(raw.data() + i * int(sizeof(float)), &x, sizeof(float));
    }
    return QString::fromLatin1(raw.toBase64());
}

inline QVector<float> FaceSignature::unpackVector(const QString &b64)
{
    const QByteArray raw = QByteArray::fromBase64(b64.toLatin1());
    const int n = raw.size() / int(sizeof(float));
    QVector<float> v(n);
    for (int i = 0; i < n; ++i)
        std::memcpy(&v[i], raw.constData() + i * int(sizeof(float)), sizeof(float));
    return v;
}

inline FaceSignature FaceSignature::compute(const EnrollmentPhoto &photo)
{
    return compute(QVector<EnrollmentPhoto>{photo});
}

inline FaceSignature FaceSignature::compute(const QVector<EnrollmentPhoto> &photos)
{
    FaceSignature sig;
    for (const EnrollmentPhoto &photo : photos) {
        if (sig.m_vectors.size() >= 5)
            break;
        if (photo.embedding.size() != 128)
            continue;
        if (sig.m_model.isEmpty())
            sig.m_model = photo.model;
        sig.m_vectors.append(l2Normalize(photo.embedding));
    }
    return sig;
}

inline QByteArray FaceSignature::toJson() const
{
    QJsonArray vectors;
    for (const QVector<float> &v : m_vectors)
        vectors.append(packVector(v));
    QJsonObject body;
    body.insert(QStringLiteral("model"), m_model);
    body.insert(QStringLiteral("vectors"), vectors);
    return QJsonDocument(body).toJson(QJsonDocument::Compact);
}

inline FaceSignature FaceSignature::fromJson(const QByteArray &json)
{
    FaceSignature sig;
    const QJsonObject body = QJsonDocument::fromJson(json).object();
    sig.m_model = body.value(QStringLiteral("model")).toString();
    const QJsonArray vectors = body.value(QStringLiteral("vectors")).toArray();
    for (const QJsonValue &value : vectors) {
        if (!value.isString())
            continue;
        const QVector<float> v = unpackVector(value.toString());
        if (v.size() == 128)
            sig.m_vectors.append(v);
    }
    return sig;
}

inline float FaceSignature::bestCosine(const QVector<float> &probe) const
{
    if (m_vectors.isEmpty())
        return -1.f;
    const QVector<float> unit = l2Normalize(probe);
    float best = -1.f;
    for (const QVector<float> &v : m_vectors) {
        const float c = cosine(unit, v);
        if (c > best)
            best = c;
    }
    return best;
}

inline FaceMatchResult FaceSignature::match(const QVector<float> &probe,
                                            const QString &probeModel) const
{
    FaceMatchResult out;
    if (m_model.isEmpty() || probeModel != m_model || m_vectors.isEmpty())
        return out;
    out.ok = true;
    out.cosine = bestCosine(probe);
    return out;
}
