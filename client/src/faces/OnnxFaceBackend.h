#pragma once

#include "FaceDetector.h"
#include "FaceEmbedder.h"

#include <QString>

/// App-only YuNet detector. Tests never call this.
FaceDetector *tpMakeOnnxFaceDetector(const QString &yunetPath);

/// App-only SFace embedder. Tests never call this.
FaceEmbedder *tpMakeOnnxFaceEmbedder(const QString &sfacePath);
