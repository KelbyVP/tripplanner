#pragma once

#include "capture/CaptureSources.h"

#include <QMutex>

/// Last-known GNSS only. No live updates. Linked on Client; JNI on Android.
class QtLocationSource : public LocationSource
{
public:
    std::optional<CaptureCoords> coords() const override;
    double accuracyM() const override;
    QString placeName() const override;

private:
    void refresh() const;

    mutable std::optional<CaptureCoords> m_coords;
    mutable double m_accuracyM{0};
    mutable QMutex m_placeLock;
    mutable bool m_placeStarted{false};
    mutable QString m_placeName;
};
