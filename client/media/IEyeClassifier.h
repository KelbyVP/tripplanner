#pragma once

#include <QByteArray>

/// Vision port the library scan calls. The eye stage lives in faces.
class IEyeClassifier
{
public:
    virtual ~IEyeClassifier() = default;
    virtual bool hasClosedEye(const QByteArray &image) const = 0;
    virtual QByteArray stageImage(const QByteArray &full) const { return full; }
};
