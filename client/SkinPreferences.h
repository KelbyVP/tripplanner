#pragma once

#include <QString>

// The device-local skin id. Look-lock does not read or write it.
class SkinPreferences
{
public:
    void save(const QString &skinId) const;
    QString load() const;

    static const char *key();
};
