#pragma once

#include <QLatin1StringView>

struct OccasionDescriptor {
    QLatin1StringView name{"occasions"};
    bool readOnly{true};
};

inline const OccasionDescriptor kOccasionDescriptor{};
