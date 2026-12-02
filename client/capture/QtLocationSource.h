#pragma once

#include "capture/CaptureSources.h"

#include <QMutex>

#include <thread>

/// Last-known GNSS only. No live updates. Linked on Client; JNI on Android.
class QtLocationSource : public LocationSource
{
public:
    ~QtLocationSource() override;

    std::optional<CaptureCoords> coords() const override;
    double accuracyM() const override;
    QString placeName() const override;

protected:
    void schedulePlaceLookup(double lat, double lon) const;
    virtual QString lookupPlace(double lat, double lon) const;

private:
    void refresh() const;

    mutable std::optional<CaptureCoords> m_coords;
    mutable double m_accuracyM{0};
    mutable QMutex m_placeLock;
    mutable bool m_placeStarted{false};
    mutable QString m_placeName;
    mutable std::thread m_placeThread;
};
