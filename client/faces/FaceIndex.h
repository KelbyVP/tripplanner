#pragma once

#include "faces/FaceDetector.h"
#include "faces/FaceSignature.h"
#include "media/ICaptureCatalog.h"
#include "media/IFaceIndexer.h"

#include <QSet>
#include <QString>
#include <QVector>

class FaceEmbedder;

struct FaceRow {
    QString id;
    QString captureId;
    DetectedFace box;
    QVector<float> embedding;
};

struct FaceMatchRow {
    QString id;
    QString faceId;
    QString userId;
};

struct GalleryRow {
    QString id;
    QString userId;
    QVector<float> embedding;
};

/// One faces/<scopeId>/index.json. Never holds face_signature. Idle only (K36).
class FaceIndex : public IFaceIndexer
{
public:
    FaceIndex(const QString &appDataRoot, const QString &scopeId);
    virtual ~FaceIndex() = default;

    QString path() const;
    QString refuseReason() const;

    void setDetector(FaceDetector *detector);
    void setEmbedder(FaceEmbedder *embedder);

    int indexIdle(const QByteArray &image, const QString &captureId);
    /// Walk visible photo/video rows and indexIdle each new id. Idle only (K36).
    int indexVisible(ICaptureCatalog &catalog, const QString &mediaRoot) override;

    QVector<FaceRow> faces() const;
    QVector<FaceMatchRow> matches() const;
    QVector<GalleryRow> gallery() const;

    void addMatch(const QString &faceId, const QString &userId);
    void addGallery(const QString &userId, const QVector<float> &embedding);

    float bestCosine(const QVector<float> &probe, const FaceSignature &signature,
                     const QString &userId, const QString &probeModel) const;

    /// Detects every face in `image` and checks whether each face matches an
    /// enrolled person in `m_gallery` or `signatures`. Returns:
    ///   -1 when detector/embedder is absent or no faces were detected (fail-closed)
    ///    0 when >= 1 face was detected and EVERY detected face matched an enrolled person
    ///  > 0 count of detected faces that matched no enrolled person
    int countUnmatchedDetectedFaces(const QByteArray &image,
                                    const QVector<FaceSignature> &signatures = {},
                                    const QString &probeModel = {}) const;

    bool knowsCapture(const QString &captureId) const;

protected:
    virtual QByteArray openBytes(const QString &absolutePath) const;

private:
    QString indexPath() const;
    void ensureLoaded() const;
    bool save() const;

    QString m_root;
    QString m_scopeId;
    FaceDetector *m_detector{nullptr};
    FaceEmbedder *m_embedder{nullptr};
    mutable bool m_loaded{false};
    mutable bool m_blocked{false};
    mutable QString m_refuse;
    mutable QSet<QString> m_seenCaptures;
    mutable QVector<FaceRow> m_faces;
    mutable QVector<FaceMatchRow> m_matches;
    mutable QVector<GalleryRow> m_gallery;
};
