#pragma once

#include "FixtureTrip.h"

#include <optional>

/// Reads a fixture file and parses it into the payload FixtureTrip applies.
class FixtureTripLoader
{
public:
    static std::optional<QJsonObject> readObject(const QString &path);
    static ParsedTripPayload parse(const QJsonObject &object);
};
