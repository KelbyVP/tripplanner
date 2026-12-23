#pragma once

#include "faces/FaceIndex.h"
#include "faces/FaceSignature.h"
#include "screening/IScreenFaceOracle.h"

#include <QString>
#include <QVector>

/// Concrete Brief 19 K8 face oracle backed by FaceIndex.
/// When every detected face in the image matches an enrolled person in
/// FaceIndex (or an enrolled FaceSignature), answers NoUnmatchedFace so the
/// traveler's own enrolled children do not trigger OtherChildren false positives.
class FaceIndexScreenOracle : public IScreenFaceOracle
{
public:
    explicit FaceIndexScreenOracle(const FaceIndex *index = nullptr,
                                   QString probeModel = QStringLiteral("sface.onnx"))
        : m_index(index)
        , m_probeModel(std::move(probeModel))
    {
    }

    void setFaceIndex(const FaceIndex *index) { m_index = index; }
    const FaceIndex *faceIndex() const { return m_index; }

    void setSignatures(const QVector<FaceSignature> &signatures) { m_signatures = signatures; }

    ScreenFaceOracle answerFor(const QByteArray &image) const override
    {
        if (!m_index)
            return ScreenFaceOracle::Absent;
        const int unmatched =
            m_index->countUnmatchedDetectedFaces(image, m_signatures, m_probeModel);
        if (unmatched < 0)
            return ScreenFaceOracle::Absent;
        return unmatched == 0 ? ScreenFaceOracle::NoUnmatchedFace
                              : ScreenFaceOracle::UnmatchedFace;
    }

private:
    const FaceIndex *m_index{nullptr};
    QVector<FaceSignature> m_signatures;
    QString m_probeModel;
};
