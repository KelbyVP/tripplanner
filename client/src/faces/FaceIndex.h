#pragma once

#include "FaceDetector.h"
#include "FaceEmbedder.h"
#include "FaceSignature.h"

#include <QJsonObject>
#include <QString>
#include <QVector>

/// One detected face box plus its embedding.
struct FaceRow {
    QString id;
    QString mediaId;
    float x = 0;
    float y = 0;
    float w = 0;
    float h = 0;
    float score = 0;
    QVector<float> embedding;
    QString model;
    QJsonObject extra;
};

/// A face bound to a users id.
struct MatchRow {
    QString id;
    QString faceId;
    QString userId;
    QJsonObject extra;
};

/// Local confirmed gallery vector. Stays in this scope.
struct GalleryRow {
    QString id;
    QString userId;
    QVector<float> embedding;
    QString model;
    QJsonObject extra;
};

/// Idle work cursor. Not a store row. Phase 5 import ignores it.
struct PendingMedia {
    QString id;
    QString mediaId;
    QString path;
};

struct PersonRef {
    QString userId;
    FaceSignature signature;
};

struct ScoreHit {
    QString userId;
    float cosine = 0;
};

/// Per-scope face ledger. One file so a search cannot see another scope.
class FaceIndex
{
public:
    FaceIndex(const QString &root, const QString &scopeId,
              FaceDetector *detector = nullptr, FaceEmbedder *embedder = nullptr);

    /// AppDataLocation after org+app TripPlanner.
    static QString defaultRoot();

    QString filePath() const;
    int version() const { return m_version; }
    QString loadError() const { return m_loadError; }

    bool load();
    bool save() const;

    /// Write path. Must not call the detector even when one is wired.
    void notifyPending(const QString &mediaId, const QString &imagePath);

    /// Idle path. The only method that calls the detector.
    void indexAtIdle();

    bool confirmMatch(const QString &faceId, const QString &userId);

    QVector<ScoreHit> score(const QVector<float> &probe, const QString &probeModel,
                            const QVector<PersonRef> &people) const;

    const QVector<FaceRow> &faces() const { return m_faces; }
    const QVector<MatchRow> &matches() const { return m_matches; }
    const QVector<GalleryRow> &gallery() const { return m_gallery; }
    const QVector<PendingMedia> &pending() const { return m_pending; }

private:
    QString m_root;
    QString m_scopeId;
    FaceDetector *m_detector = nullptr;
    FaceEmbedder *m_embedder = nullptr;
    int m_version = 1;
    QString m_loadError;
    QVector<FaceRow> m_faces;
    QVector<MatchRow> m_matches;
    QVector<GalleryRow> m_gallery;
    QVector<PendingMedia> m_pending;
    QJsonObject m_extraTop;
};
