#pragma once

#include "capture/EyeState.h"

#include <QString>

/// Production OCEC load. Compiled into TripPlannerApp only. ctest injects FakeEyeClassifier.
class OcecEyeBackend : public EyeClassifier
{
public:
    explicit OcecEyeBackend(const QString &modelDir = {});
    bool isClosed(const QByteArray &crop) const override;
    QString modelFileName() const;
    static QString modelFileNameStatic();

private:
    QString m_path;
};
