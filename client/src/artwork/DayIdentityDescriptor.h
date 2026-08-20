#pragma once

#include <QLatin1StringView>

struct DayIdentityDescriptor {
    QLatin1StringView name{"day-identity"};
    bool readOnly{true};
};

inline const DayIdentityDescriptor kDayIdentityDescriptor{};
