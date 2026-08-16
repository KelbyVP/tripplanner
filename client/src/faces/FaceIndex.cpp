#include "FaceIndex.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QRect>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <cmath>

namespace {

constexpr int kVersion = 1;

const QStringList kFaceKeys = {
    QStringLiteral("id"), QStringLiteral("media_id"),
    QStringLiteral("x"), QStringLiteral("y"), QStringLiteral("w"), QStringLiteral("h"),
    QStringLiteral("score"), QStringLiteral("embedding"), QStringLiteral("model")};
const QStringList kMatchKeys = {
    QStringLiteral("id"), QStringLiteral("face_id"), QStringLiteral("user_id")};
const QStringList kGalleryKeys = {
    QStringLiteral("id"), QStringLiteral("user_id"), QStringLiteral("embedding"),
    QStringLiteral("model")};
const QStringList kTopKeys = {
    QStringLiteral("version"), QStringLiteral("faces"), QStringLiteral("matches"),
    QStringLiteral("gallery"), QStringLiteral("pending"), QStringLiteral("face_signature")};

QString newId()
{
    return QUuid::createUuid().toString(QUuid::WithoutBraces);
}

QJsonObject leftovers(const QJsonObject &obj, const QStringList &known)
{
    QJsonObject extra;
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        if (!known.contains(it.key()))
            extra.insert(it.key(), it.value());
    }
    return extra;
}

void applyExtra(QJsonObject *obj, const QJsonObject &extra)
{
    for (auto it = extra.begin(); it != extra.end(); ++it)
        obj->insert(it.key(), it.value());
}

bool atomicWrite(const QString &path, const QByteArray &bytes)
{
    const QString tmp = path + QStringLiteral(".tmp");
    QFile f(tmp);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    f.write(bytes);
    f.flush();
    f.close();
    QFile::remove(path);
    return QFile::rename(tmp, path);
}

QJsonObject faceToJson(const FaceRow &row)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), row.id);
    obj.insert(QStringLiteral("media_id"), row.mediaId);
    obj.insert(QStringLiteral("x"), static_cast<double>(row.x));
    obj.insert(QStringLiteral("y"), static_cast<double>(row.y));
    obj.insert(QStringLiteral("w"), static_cast<double>(row.w));
    obj.insert(QStringLiteral("h"), static_cast<double>(row.h));
    obj.insert(QStringLiteral("score"), static_cast<double>(row.score));
    obj.insert(QStringLiteral("embedding"), FaceSignature::encodeVector(row.embedding));
    obj.insert(QStringLiteral("model"), row.model);
    applyExtra(&obj, row.extra);
    return obj;
}

FaceRow faceFromJson(const QJsonObject &obj)
{
    FaceRow row;
    row.id = obj.value(QStringLiteral("id")).toString();
    row.mediaId = obj.value(QStringLiteral("media_id")).toString();
    row.x = static_cast<float>(obj.value(QStringLiteral("x")).toDouble());
    row.y = static_cast<float>(obj.value(QStringLiteral("y")).toDouble());
    row.w = static_cast<float>(obj.value(QStringLiteral("w")).toDouble());
    row.h = static_cast<float>(obj.value(QStringLiteral("h")).toDouble());
    row.score = static_cast<float>(obj.value(QStringLiteral("score")).toDouble());
    row.embedding = FaceSignature::decodeVector(obj.value(QStringLiteral("embedding")).toString());
    row.model = obj.value(QStringLiteral("model")).toString();
    row.extra = leftovers(obj, kFaceKeys);
    if (row.id.isEmpty())
        row.id = newId();
    return row;
}

QJsonObject matchToJson(const MatchRow &row)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), row.id);
    obj.insert(QStringLiteral("face_id"), row.faceId);
    obj.insert(QStringLiteral("user_id"), row.userId);
    applyExtra(&obj, row.extra);
    return obj;
}

MatchRow matchFromJson(const QJsonObject &obj)
{
    MatchRow row;
    row.id = obj.value(QStringLiteral("id")).toString();
    row.faceId = obj.value(QStringLiteral("face_id")).toString();
    row.userId = obj.value(QStringLiteral("user_id")).toString();
    row.extra = leftovers(obj, kMatchKeys);
    if (row.id.isEmpty())
        row.id = newId();
    return row;
}

QJsonObject galleryToJson(const GalleryRow &row)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), row.id);
    obj.insert(QStringLiteral("user_id"), row.userId);
    obj.insert(QStringLiteral("embedding"), FaceSignature::encodeVector(row.embedding));
    obj.insert(QStringLiteral("model"), row.model);
    applyExtra(&obj, row.extra);
    return obj;
}

GalleryRow galleryFromJson(const QJsonObject &obj)
{
    GalleryRow row;
    row.id = obj.value(QStringLiteral("id")).toString();
    row.userId = obj.value(QStringLiteral("user_id")).toString();
    row.embedding = FaceSignature::decodeVector(obj.value(QStringLiteral("embedding")).toString());
    row.model = obj.value(QStringLiteral("model")).toString();
    row.extra = leftovers(obj, kGalleryKeys);
    if (row.id.isEmpty())
        row.id = newId();
    return row;
}

QJsonObject pendingToJson(const PendingMedia &row)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("id"), row.id);
    obj.insert(QStringLiteral("media_id"), row.mediaId);
    obj.insert(QStringLiteral("path"), row.path);
    return obj;
}

PendingMedia pendingFromJson(const QJsonObject &obj)
{
    PendingMedia row;
    row.id = obj.value(QStringLiteral("id")).toString();
    row.mediaId = obj.value(QStringLiteral("media_id")).toString();
    row.path = obj.value(QStringLiteral("path")).toString();
    if (row.id.isEmpty())
        row.id = newId();
    return row;
}

QImage cropFace(const QImage &img, const DetectedFace &box)
{
    QRect r(static_cast<int>(box.x), static_cast<int>(box.y),
            std::max(1, static_cast<int>(box.w)),
            std::max(1, static_cast<int>(box.h)));
    return img.copy(r.intersected(img.rect()));
}

} // namespace

FaceIndex::FaceIndex(const QString &root, const QString &scopeId,
                     FaceDetector *detector, FaceEmbedder *embedder)
    : m_root(QDir::cleanPath(QFileInfo(root).absoluteFilePath()))
    , m_scopeId(scopeId)
    , m_detector(detector)
    , m_embedder(embedder)
{
}

QString FaceIndex::defaultRoot()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

QString FaceIndex::filePath() const
{
    return QDir(m_root).filePath(QStringLiteral("faces/") + m_scopeId
                                 + QStringLiteral("/index.json"));
}

bool FaceIndex::load()
{
    m_loadError.clear();
    const QString path = filePath();
    if (!QFileInfo::exists(path)) {
        m_version = kVersion;
        m_faces.clear();
        m_matches.clear();
        m_gallery.clear();
        m_pending.clear();
        m_extraTop = {};
        return true;
    }
    QFile f(path);
    const QJsonDocument doc = f.open(QIODevice::ReadOnly)
        ? QJsonDocument::fromJson(f.readAll())
        : QJsonDocument();
    if (!doc.isObject()) {
        m_loadError = QStringLiteral("index_corrupt");
        return false;
    }
    const QJsonObject obj = doc.object();
    const int ver = obj.value(QStringLiteral("version")).toInt(-1);
    if (ver > kVersion) {
        m_loadError = QStringLiteral("version %1 refused").arg(ver);
        return false;
    }
    if (ver < 1) {
        m_loadError = QStringLiteral("index_corrupt");
        return false;
    }

    QVector<FaceRow> faces;
    for (const QJsonValue &v : obj.value(QStringLiteral("faces")).toArray())
        faces.append(faceFromJson(v.toObject()));
    QVector<MatchRow> matches;
    for (const QJsonValue &v : obj.value(QStringLiteral("matches")).toArray())
        matches.append(matchFromJson(v.toObject()));
    QVector<GalleryRow> gallery;
    for (const QJsonValue &v : obj.value(QStringLiteral("gallery")).toArray())
        gallery.append(galleryFromJson(v.toObject()));
    QVector<PendingMedia> pending;
    for (const QJsonValue &v : obj.value(QStringLiteral("pending")).toArray())
        pending.append(pendingFromJson(v.toObject()));

    m_version = kVersion;
    m_faces = std::move(faces);
    m_matches = std::move(matches);
    m_gallery = std::move(gallery);
    m_pending = std::move(pending);
    m_extraTop = leftovers(obj, kTopKeys);
    return true;
}

bool FaceIndex::save() const
{
    const QString path = filePath();
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    QJsonObject obj;
    QJsonArray faces;
    for (const FaceRow &row : m_faces)
        faces.append(faceToJson(row));
    QJsonArray matches;
    for (const MatchRow &row : m_matches)
        matches.append(matchToJson(row));
    QJsonArray gallery;
    for (const GalleryRow &row : m_gallery)
        gallery.append(galleryToJson(row));
    QJsonArray pending;
    for (const PendingMedia &row : m_pending)
        pending.append(pendingToJson(row));
    obj.insert(QStringLiteral("faces"), faces);
    obj.insert(QStringLiteral("matches"), matches);
    obj.insert(QStringLiteral("gallery"), gallery);
    obj.insert(QStringLiteral("pending"), pending);
    applyExtra(&obj, m_extraTop);
    obj.remove(QStringLiteral("face_signature"));
    const QByteArray rest = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    return atomicWrite(path, QByteArrayLiteral("{\"version\":1,") + rest.mid(1));
}

void FaceIndex::notifyPending(const QString &mediaId, const QString &imagePath)
{
    if (mediaId.isEmpty() || imagePath.isEmpty())
        return;
    for (const PendingMedia &row : m_pending) {
        if (row.mediaId == mediaId)
            return;
    }
    PendingMedia row;
    row.id = newId();
    row.mediaId = mediaId;
    row.path = imagePath;
    m_pending.append(row);
    save();
}

void FaceIndex::indexAtIdle()
{
    if (!m_detector || !m_embedder)
        return;
    QVector<PendingMedia> keep;
    for (const PendingMedia &row : m_pending) {
        bool have = false;
        for (const FaceRow &face : m_faces) {
            if (face.mediaId == row.mediaId) {
                have = true;
                break;
            }
        }
        if (have)
            continue;
        if (!QFileInfo::exists(row.path)) {
            keep.append(row);
            continue;
        }
        const QImage img(row.path);
        if (img.isNull()) {
            keep.append(row);
            continue;
        }
        const QVector<DetectedFace> boxes = m_detector->detect(img);
        for (const DetectedFace &box : boxes) {
            const QVector<float> emb = FaceSignature::l2Normalize(m_embedder->embed(cropFace(img, box)));
            if (emb.size() != FaceSignature::kDim)
                continue;
            FaceRow face;
            face.id = newId();
            face.mediaId = row.mediaId;
            face.x = box.x;
            face.y = box.y;
            face.w = box.w;
            face.h = box.h;
            face.score = box.score;
            face.embedding = emb;
            face.model = m_embedder->modelId();
            m_faces.append(face);
        }
    }
    m_pending = keep;
    save();
}

bool FaceIndex::confirmMatch(const QString &faceId, const QString &userId)
{
    if (faceId.isEmpty() || userId.isEmpty())
        return false;
    const FaceRow *face = nullptr;
    for (const FaceRow &row : m_faces) {
        if (row.id == faceId) {
            face = &row;
            break;
        }
    }
    if (!face)
        return false;
    for (const MatchRow &row : m_matches) {
        if (row.faceId == faceId)
            return row.userId == userId;
    }
    MatchRow match;
    match.id = newId();
    match.faceId = faceId;
    match.userId = userId;
    m_matches.append(match);
    GalleryRow gal;
    gal.id = newId();
    gal.userId = userId;
    gal.embedding = face->embedding;
    gal.model = face->model;
    m_gallery.append(gal);
    save();
    return true;
}

QVector<ScoreHit> FaceIndex::score(const QVector<float> &probe, const QString &probeModel,
                                  const QVector<PersonRef> &people) const
{
    const QVector<float> n = FaceSignature::l2Normalize(probe);
    if (n.isEmpty())
        return {};
    QVector<ScoreHit> hits;
    for (const PersonRef &person : people) {
        float best = -2.f;
        if (person.signature.modelMatches(probeModel))
            best = person.signature.bestCosine(n);
        for (const GalleryRow &row : m_gallery) {
            if (row.userId != person.userId)
                continue;
            if (row.model != probeModel)
                continue;
            const float c = FaceSignature::cosine(n, row.embedding);
            if (c > best)
                best = c;
        }
        if (best > -2.f)
            hits.append({person.userId, best});
    }
    std::sort(hits.begin(), hits.end(),
              [](const ScoreHit &a, const ScoreHit &b) { return a.cosine > b.cosine; });
    return hits;
}
