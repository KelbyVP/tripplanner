#pragma once

#include "faces/FaceIndex.h"

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>

namespace FaceSignatureStore {

QJsonObject faceToJson(const FaceRow &row);
FaceRow faceFromJson(const QJsonObject &json);
QJsonObject matchToJson(const FaceMatchRow &row);
FaceMatchRow matchFromJson(const QJsonObject &json);
QJsonObject galleryToJson(const GalleryRow &row);
GalleryRow galleryFromJson(const QJsonObject &json);
QByteArray ledgerDocument(const QJsonArray &faces, const QJsonArray &matches,
                          const QJsonArray &gallery);

} // namespace FaceSignatureStore
