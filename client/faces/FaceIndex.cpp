#include "faces/FaceIndex.h"
#include "faces/FaceSignatureStore.h"

#include "JsonFileStore.h"
#include "faces/FaceEmbedder.h"
#include "faces/FaceModelSpec.h"
#include "RecordId.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QUuid>

namespace {

const QString kVersion = QStringLiteral("version");
const QString kFaces = QStringLiteral("faces");
const QString kMatches = QStringLiteral("matches");
const QString kGallery = QStringLiteral("gallery");

QString newId()
{
    return newRecordId();
}


} // namespace

FaceIndex::FaceIndex(const QString &appDataRoot, const QString &scopeId)
    : m_root(appDataRoot)
    , m_scopeId(scopeId)
{
}

QString FaceIndex::path() const
{
    return indexPath();
}

QString FaceIndex::indexPath() const
{
    if (m_root.isEmpty() || m_scopeId.isEmpty())
        return {};
    return QDir(m_root).filePath(QStringLiteral("faces/") + m_scopeId
                                 + QStringLiteral("/index.json"));
}

QString FaceIndex::refuseReason() const
{
    ensureLoaded();
    return m_refuse;
}

void FaceIndex::setDetector(FaceDetector *detector)
{
    m_detector = detector;
}

void FaceIndex::setEmbedder(FaceEmbedder *embedder)
{
    m_embedder = embedder;
}

void FaceIndex::ensureLoaded() const
{
    if (m_loaded)
        return;
    m_loaded = true;
    const QString file = indexPath();
    if (file.isEmpty())
        return;
    if (!QFileInfo::exists(file)
        && !QFileInfo::exists(JsonFileStore::tempPathFor(file)))
        return;

    QJsonObject body;
    if (!JsonFileStore::read(file, &body)) {
        m_blocked = true;
        m_refuse = QStringLiteral("index corrupt");
        return;
    }
    if (body.value(kVersion).toInt() != 1) {
        m_blocked = true;
        m_refuse = QStringLiteral("unsupported version");
        return;
    }
    for (const QJsonValue &value : body.value(kFaces).toArray()) {
        if (value.isObject())
            m_faces.append(FaceSignatureStore::faceFromJson(value.toObject()));
    }
    for (const QJsonValue &value : body.value(kMatches).toArray()) {
        if (value.isObject())
            m_matches.append(FaceSignatureStore::matchFromJson(value.toObject()));
    }
    for (const QJsonValue &value : body.value(kGallery).toArray()) {
        if (value.isObject())
            m_gallery.append(FaceSignatureStore::galleryFromJson(value.toObject()));
    }
}

bool FaceIndex::save() const
{
    const QString file = indexPath();
    if (file.isEmpty() || m_blocked)
        return false;
    QJsonArray faces;
    for (const FaceRow &row : m_faces)
        faces.append(FaceSignatureStore::faceToJson(row));
    QJsonArray matches;
    for (const FaceMatchRow &row : m_matches)
        matches.append(FaceSignatureStore::matchToJson(row));
    QJsonArray gallery;
    for (const GalleryRow &row : m_gallery)
        gallery.append(FaceSignatureStore::galleryToJson(row));
    return JsonFileStore::writeBytes(file, FaceSignatureStore::ledgerDocument(faces, matches, gallery));
}

QByteArray FaceIndex::openBytes(const QString &absolutePath) const
{
    QFile file(absolutePath);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

bool FaceIndex::knowsCapture(const QString &captureId) const
{
    ensureLoaded();
    if (m_seenCaptures.contains(captureId))
        return true;
    for (const FaceRow &row : m_faces) {
        if (row.captureId == captureId)
            return true;
    }
    return false;
}

int FaceIndex::indexVisible(ICaptureCatalog &catalog, const QString &mediaRoot)
{
    int added = 0;
    const QVector<CaptureRecord> rows = catalog.listVisible();
    for (const CaptureRecord &row : rows) {
        QString rel = row.path;
        if (row.kind == QLatin1String("video"))
            rel = row.poster;
        if (rel.isEmpty())
            continue;
        if (row.kind != QLatin1String("photo") && row.kind != QLatin1String("video"))
            continue;
        if (knowsCapture(row.id))
            continue;
        added += indexIdle(openBytes(QDir(mediaRoot).filePath(rel)), row.id);
    }
    return added;
}

int FaceIndex::indexIdle(const QByteArray &image, const QString &captureId)
{
    ensureLoaded();
    if (m_blocked || indexPath().isEmpty() || !m_detector)
        return 0;
    if (knowsCapture(captureId))
        return 0;
    const QVector<DetectedFace> boxes = m_detector->detect(image);
    m_seenCaptures.insert(captureId);
    int added = 0;
    for (const DetectedFace &box : boxes) {
        FaceRow row;
        row.id = newId();
        row.captureId = captureId;
        row.box = box;
        if (m_embedder)
            row.embedding = FaceSignature::l2Normalize(m_embedder->embed(image, box));
        m_faces.append(row);
        ++added;
    }
    if (added > 0)
        save();
    return added;
}

QVector<FaceRow> FaceIndex::faces() const
{
    ensureLoaded();
    return m_faces;
}

QVector<FaceMatchRow> FaceIndex::matches() const
{
    ensureLoaded();
    return m_matches;
}

QVector<GalleryRow> FaceIndex::gallery() const
{
    ensureLoaded();
    return m_gallery;
}

void FaceIndex::addMatch(const QString &faceId, const QString &userId)
{
    ensureLoaded();
    if (m_blocked || indexPath().isEmpty())
        return;
    FaceMatchRow row;
    row.id = newId();
    row.faceId = faceId;
    row.userId = userId;
    m_matches.append(row);
    save();
}

void FaceIndex::addGallery(const QString &userId, const QVector<float> &embedding)
{
    ensureLoaded();
    if (m_blocked || indexPath().isEmpty())
        return;
    GalleryRow row;
    row.id = newId();
    row.userId = userId;
    row.embedding = FaceSignature::l2Normalize(embedding);
    m_gallery.append(row);
    save();
}

float FaceIndex::bestCosine(const QVector<float> &probe,
                            const FaceSignature &signature,
                            const QString &userId,
                            const QString &probeModel) const
{
    ensureLoaded();
    float best = -1.f;
    const FaceMatchResult hit = signature.match(probe, probeModel);
    if (hit.ok)
        best = hit.cosine;
    const QVector<float> unit = FaceSignature::l2Normalize(probe);
    for (const GalleryRow &row : m_gallery) {
        if (row.userId != userId)
            continue;
        const float c = FaceSignature::cosine(unit, row.embedding);
        if (c > best)
            best = c;
    }
    return best;
}

int FaceIndex::countUnmatchedDetectedFaces(const QByteArray &image,
                                           const QVector<FaceSignature> &signatures,
                                           const QString &probeModel) const
{
    ensureLoaded();
    if (m_blocked || !m_detector || !m_embedder || image.isEmpty())
        return -1;
    const QVector<DetectedFace> boxes = m_detector->detect(image);
    if (boxes.isEmpty())
        return -1;
    if (m_gallery.isEmpty() && signatures.isEmpty())
        return boxes.size();

    int unmatched = 0;
    for (const DetectedFace &box : boxes) {
        const QVector<float> unit = FaceSignature::l2Normalize(m_embedder->embed(image, box));
        if (unit.isEmpty()) {
            ++unmatched;
            continue;
        }
        bool matched = false;
        for (const GalleryRow &row : m_gallery) {
            if (row.userId.isEmpty() || row.embedding.isEmpty())
                continue;
            if (FaceSignature::cosine(unit, row.embedding) >= kSfaceCosineFloor) {
                matched = true;
                break;
            }
        }
        if (!matched) {
            for (const FaceSignature &sig : signatures) {
                if (sig.match(unit, probeModel).ok) {
                    matched = true;
                    break;
                }
            }
        }
        if (!matched)
            ++unmatched;
    }
    return unmatched;
}
