#include "UpdateApplier.h"

#include "AndroidPackageInstaller.h"
#include "AppPaths.h"

#include <QDir>
#include <QFileInfo>

UpdateApplier::UpdateApplier(QObject *parent)
    : QObject(parent)
{
}

QString UpdateApplier::targetDownloadPath(const QString &version)
{
    QString baseDir = AppPaths::cache();
    if (baseDir.isEmpty())
        baseDir = AppPaths::temp();
    QString updateDir = QDir(baseDir).filePath(QStringLiteral("updates"));
    QDir().mkpath(updateDir);
    return QDir(updateDir).filePath(QStringLiteral("TripPlanner-%1.apk").arg(version));
}

bool UpdateApplier::applyPackage(const QString &packagePath, QString *errorOut)
{
    AndroidPackageInstaller installer;
    return installer.apply(packagePath, errorOut);
}
