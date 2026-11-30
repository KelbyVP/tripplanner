#pragma once

#include <QDateTime>

class ClockSource
{
public:
    virtual ~ClockSource() = default;
    virtual QDateTime utcNow() const = 0;
    virtual QDateTime wallNow() const = 0;
};
