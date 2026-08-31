#include "faces/FaceIndex.h"

#include "JsonFileStore.h"
#include "capture/CaptureIndex.h"
#include "faces/FaceEmbedder.h"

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
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QJsonObject boxToJson(const DetectedFace &box)
{
    QJsonObject json;
    json.insert(QStringLiteral("x"), box.x);
    json.insert(QStringLiteral("y"), box.y);
    json.insert(QStringLiteral("w"), box.w);
    json.insert(QStringLiteral("h"), box.h);
    json.insert(QStringLiteral("score"), box.score);
    return json;
}

DetectedFace boxFromJson(const QJsonObject &json)
{
    DetectedFace box;
    box.x = float(json.value(QStringLiteral("x")).toDouble());
    box.y = float(json.value(QStringLiteral("y")).toDouble());
    box.w = float(json.value(QStringLiteral("w")).toDouble());
    box.h = float(json.value(QStringLiteral("h")).toDouble());
    box.score = float(json.value(QStringLiteral("score")).toDouble());
    return box;
}

QJsonObject faceToJson(const FaceRow &row)
{
    QJsonObject json;
    json.insert(QStringLiteral("id"), row.id);
    json.insert(QStringLiteral("capture_id"), row.captureId);
    json.insert(QStringLiteral("box"), boxToJson(row.box));
    json.insert(QStringLiteral("embedding"), FaceSignature::packVector(row.embedding));
    return json;
}

FaceRow faceFromJson(const QJsonObject &json)
{
    FaceRow row;
    row.id = json.value(QStringLiteral("id")).toString();
    row.captureId = json.value(QStringLiteral("capture_id")).toString();
    row.box = boxFromJson(json.value(QStringLiteral("box")).toObject());
    row.embedding = FaceSignature::unpackVector(
        json.value(QStringLiteral("embedding")).toString());
    return row;
}

QJsonObject matchToJson(const FaceMatchRow &row)
{
    QJsonObject json;
    json.insert(QStringLiteral("id"), row.id);
    json.insert(QStringLiteral("face_id"), row.faceId);
    json.insert(QStringLiteral("user_id"), row.userId);
    return json;
}

FaceMatchRow matchFromJson(const QJsonObject &json)
{
    FaceMatchRow row;
    row.id = json.value(QStringLiteral("id")).toString();
    row.faceId = json.value(QStringLiteral("face_id")).toString();
    row.userId = json.value(QStringLiteral("user_id")).toString();
    return row;
}

QJsonObject galleryToJson(const GalleryRow &row)
{
    QJsonObject json;
    json.insert(QStringLiteral("id"), row.id);
    json.insert(QStringLiteral("user_id"), row.userId);
    json.insert(QStringLiteral("embedding"), FaceSignature::packVector(row.embedding));
    return json;
}

GalleryRow galleryFromJson(const QJsonObject &json)
{
    GalleryRow row;
    row.id = json.value(QStringLiteral("id")).toString();
    row.userId = json.value(QStringLiteral("user_id")).toString();
    row.embedding = FaceSignature::unpackVector(
        json.value(QStringLiteral("embedding")).toString());
    return row;
}

QByteArray jsonValue(const QJsonArray &value)
{
    return QJsonDocument(value).toJson(QJsonDocument::Compact);
}

QByteArray ledgerDocument(const QJsonArray &faces, const QJsonArray &matches,
                          const QJsonArray &gallery)
{
    QByteArray out;
    out += QByteArrayLiteral("{\n    \"version\": 1,\n    \"faces\": ");
    out += jsonValue(faces);
    out += QByteArrayLiteral(",\n    \"matches\": ");
    out += jsonValue(matches);
    out += QByteArrayLiteral(",\n    \"gallery\": ");
    out += jsonValue(gallery);
    out += QByteArrayLiteral("\n}\n");
    return out;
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
            m_faces.append(faceFromJson(value.toObject()));
    }
    for (const QJsonValue &value : body.value(kMatches).toArray()) {
        if (value.isObject())
            m_matches.append(matchFromJson(value.toObject()));
    }
    for (const QJsonValue &value : body.value(kGallery).toArray()) {
        if (value.isObject())
            m_gallery.append(galleryFromJson(value.toObject()));
    }
}

bool FaceIndex::save() const
{
    const QString file = indexPath();
    if (file.isEmpty() || m_blocked)
        return false;
    QJsonArray faces;
    for (const FaceRow &row : m_faces)
        faces.append(faceToJson(row));
    QJsonArray matches;
    for (const FaceMatchRow &row : m_matches)
        matches.append(matchToJson(row));
    QJsonArray gallery;
    for (const GalleryRow &row : m_gallery)
        gallery.append(galleryToJson(row));
    return JsonFileStore::writeBytes(file, ledgerDocument(faces, matches, gallery));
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

int FaceIndex::indexVisible(CaptureIndex *index, const QString &mediaRoot)
{
    if (!index)
        return 0;
    int added = 0;
    const QVector<CaptureRecord> rows = index->listVisible();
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
