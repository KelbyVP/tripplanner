#include "UpdateApplier.h"

#include "AndroidPackageInstaller.h"
#include "AppPaths.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QProcess>

namespace {

QString extensionFromArtifact(const QUrl &artifactUrl, UpdatePlatform platform)
{
    const QString path = artifactUrl.path().trimmed();
    const QString lower = path.toLower();
    if (lower.endsWith(QLatin1String(".msixbundle")))
        return QStringLiteral(".msixbundle");
    const QString suffix = QFileInfo(path).suffix().trimmed().toLower();
    static const QStringList kKnown = {
        QStringLiteral("apk"),
        QStringLiteral("exe"),
        QStringLiteral("msi"),
        QStringLiteral("msix"),
        QStringLiteral("zip"),
    };
    if (kKnown.contains(suffix))
        return QLatin1Char('.') + suffix;
    if (platform == UpdatePlatform::WindowsX64)
        return QStringLiteral(".exe");
    return QStringLiteral(".apk");
}

} // namespace

UpdateApplier::UpdateApplier(QObject *parent)
    : QObject(parent)
{
}

QString UpdateApplier::sanitizeVersionToken(const QString &version)
{
    QString cleaned = version.trimmed();
    for (QChar &ch : cleaned) {
        if (!ch.isLetterOrNumber() && ch != QLatin1Char('.') && ch != QLatin1Char('_')
            && ch != QLatin1Char('-')) {
            ch = QLatin1Char('_');
        }
    }
    while (cleaned.contains(QStringLiteral("..")))
        cleaned.replace(QStringLiteral(".."), QStringLiteral("_"));
    cleaned = cleaned.trimmed();
    while (cleaned.startsWith(QLatin1Char('.')) || cleaned.startsWith(QLatin1Char('_')))
        cleaned.remove(0, 1);
    return cleaned.isEmpty() ? QStringLiteral("latest") : cleaned;
}

QString UpdateApplier::targetDownloadPath(const QString &version,
                                          const QUrl &artifactUrl,
                                          UpdatePlatform platform)
{
    QString baseDir = AppPaths::cache();
    if (baseDir.isEmpty())
        baseDir = AppPaths::temp();
    const QString updateDir = QDir(baseDir).filePath(QStringLiteral("updates"));
    QDir().mkpath(updateDir);
    const QString safeVer = sanitizeVersionToken(version);
    const QString ext = extensionFromArtifact(artifactUrl, platform);
    return QDir(updateDir).filePath(QStringLiteral("TripPlanner-%1%2").arg(safeVer, ext));
}

bool UpdateApplier::applyWindowsPackage(const QString &packagePath,
                                        QString *errorOut,
                                        bool dryRun)
{
    const QFileInfo fi(packagePath);
    if (packagePath.trimmed().isEmpty() || !fi.exists() || !fi.isFile()) {
        if (errorOut)
            *errorOut = QStringLiteral("Downloaded update package does not exist.");
        return false;
    }
    const QString lowerName = fi.fileName().toLower();
    if (lowerName.endsWith(QLatin1String(".apk"))) {
        if (errorOut)
            *errorOut = QStringLiteral("Android APK packages cannot be installed on Windows.");
        return false;
    }
    const bool isExe = lowerName.endsWith(QLatin1String(".exe"));
    const bool isDesktopBundle = lowerName.endsWith(QLatin1String(".msi"))
        || lowerName.endsWith(QLatin1String(".msix"))
        || lowerName.endsWith(QLatin1String(".msixbundle"))
        || lowerName.endsWith(QLatin1String(".zip"));
    if (!isExe && !isDesktopBundle) {
        if (errorOut)
            *errorOut = QStringLiteral("Unsupported Windows update package format.");
        return false;
    }
    if (dryRun)
        return true;
    const bool launched = isExe
        ? QProcess::startDetached(fi.absoluteFilePath(), {})
        : QDesktopServices::openUrl(QUrl::fromLocalFile(fi.absoluteFilePath()));
    if (!launched && errorOut)
        *errorOut = QStringLiteral("Could not launch the Windows update installer.");
    return launched;
}

bool UpdateApplier::applyPackage(const QString &packagePath, QString *errorOut)
{
#if defined(Q_OS_ANDROID)
    AndroidPackageInstaller installer;
    return installer.apply(packagePath, errorOut);
#elif defined(Q_OS_WIN)
    return applyWindowsPackage(packagePath, errorOut, false);
#else
    AndroidPackageInstaller installer;
    return installer.apply(packagePath, errorOut);
#endif
}
