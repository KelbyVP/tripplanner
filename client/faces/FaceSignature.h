#pragma once

#include "faces/EnrollmentPhoto.h"

#include <QByteArray>
#include <QString>
#include <QVector>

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
