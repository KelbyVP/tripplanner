#pragma once

#include "DayIdentity.h"

#include <QString>

class DayIdentityCache
{
public:
    explicit DayIdentityCache(const QString &directory);
    bool write(const DayIdentitySnapshot &snapshot);
    bool read(DayIdentitySnapshot *out) const;

private:
    QString m_path;
};
