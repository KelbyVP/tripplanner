#pragma once

#include "faces/FaceDetector.h"
#include "faces/FaceEmbedder.h"

#include <QString>

#include <atomic>
#include <memory>

/// YuNet detect + SFace 128-d embed. Linked on TripPlannerApp only. ctest never loads it.
class OnnxFaceBackend : public FaceDetector, public FaceEmbedder
{
public:
    explicit OnnxFaceBackend(const QString &modelDir = {});
    ~OnnxFaceBackend() override;

    QVector<DetectedFace> detect(const QByteArray &image) override;
    QVector<float> embed(const QByteArray &image, const DetectedFace &face) override;

private:
    struct SharedState {
        std::shared_ptr<std::atomic<bool>> cancelled{std::make_shared<std::atomic<bool>>(false)};
    };

    QString m_yunet;
    QString m_sface;
    std::shared_ptr<SharedState> m_state{std::make_shared<SharedState>()};
};
