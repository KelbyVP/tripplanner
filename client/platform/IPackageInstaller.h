#pragma once

#include <QString>

// Installs a downloaded package. Desktop refuses. Android opens the package
// installer. The implementation lives with the host update tools.
class IPackageInstaller
{
public:
    virtual ~IPackageInstaller() = default;
    virtual bool apply(const QString &packagePath, QString *errorOut) = 0;
};
