#pragma once

#include "capture/CaptureSources.h"

/// Last-known GNSS only. No live updates. Linked on Client; JNI on Android.
class QtLocationSource : public LocationSource
{
public:
    std::optional<CaptureCoords> coords() const override;
    double accuracyM() const override;
    QString placeName() const override;
    qint64 fixTimestampMs() const override;

private:
    void refresh() const;

    mutable std::optional<CaptureCoords> m_coords;
    mutable double m_accuracyM{0};
    mutable qint64 m_fixMs{0};
    mutable bool m_tried{false};
};
