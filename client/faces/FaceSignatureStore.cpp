#include "faces/FaceSignatureStore.h"

#include "faces/FaceEmbedder.h"

#include <QJsonDocument>

namespace FaceSignatureStore {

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
} // namespace FaceSignatureStore
