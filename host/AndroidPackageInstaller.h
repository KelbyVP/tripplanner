#pragma once

#include "platform/IPackageInstaller.h"

class AndroidPackageInstaller final : public IPackageInstaller
{
public:
    bool apply(const QString &packagePath, QString *errorOut) override;
};
