#pragma once

#include "capture/CaptureIndex.h"

#include <QString>

#include <optional>

class LocationSource
{
public:
    virtual ~LocationSource() = default;
    virtual std::optional<CaptureCoords> coords() const = 0;
    virtual double accuracyM() const = 0;
    virtual QString placeName() const = 0;
    // There is no fix timestamp here on purpose. W5 struck it on 2026-09-06:
    // the only stamp Qt Positioning can hand back is the platform's own
    // system-clock copy, and a clock cannot corroborate itself.
};
