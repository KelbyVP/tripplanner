#include "UpdateApplier.h"

#include "AndroidPackageInstaller.h"
#include "AppPaths.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QProcess>
#include <QUuid>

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

QString psSingleQuoted(const QString &raw)
{
    QString escaped = raw;
    escaped.replace(QLatin1Char('\''), QStringLiteral("''"));
    return QLatin1Char('\'') + escaped + QLatin1Char('\'');
}

} // namespace

UpdateApplier::UpdateApplier(QObject *parent)
    : QObject(parent)
{
}

QStringList UpdateApplier::innoSilentInstallArgs()
{
    return {
        QStringLiteral("/VERYSILENT"),
        QStringLiteral("/SUPPRESSMSGBOXES"),
        QStringLiteral("/NORESTART"),
        QStringLiteral("/CLOSEAPPLICATIONS"),
        QStringLiteral("/RESTARTAPPLICATIONS"),
    };
}

QString UpdateApplier::buildWindowsZipSwapScript(const QString &zipPath,
                                                 const QString &installDir,
                                                 qint64 parentPid,
                                                 const QString &exeName)
{
    const QString stageToken = QUuid::createUuid().toString(QUuid::Id128).left(12);
    return QStringLiteral(
               "$ErrorActionPreference = 'Stop'\r\n"
               "if (%1 -gt 0 -and (Get-Process -Id %1 -ErrorAction SilentlyContinue)) { Wait-Process -Id %1 -Timeout 60 -ErrorAction SilentlyContinue }\r\n"
               "$stage = Join-Path $env:TEMP 'tp-zip-swap-%2'\r\n"
               "if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }\r\n"
               "New-Item -ItemType Directory -Path $stage | Out-Null\r\n"
               "try {\r\n"
               "    Expand-Archive -LiteralPath %3 -DestinationPath $stage -Force\r\n"
               "    Copy-Item -Path (Join-Path $stage '*') -Destination %4 -Recurse -Force\r\n"
               "} finally {\r\n"
               "    Remove-Item -LiteralPath $stage -Recurse -Force -ErrorAction SilentlyContinue\r\n"
               "}\r\n"
               "$relaunch = Join-Path %4 %5\r\n"
               "if (Test-Path -LiteralPath $relaunch) { Start-Process -FilePath $relaunch }\r\n")
        .arg(QString::number(parentPid),
             stageToken,
             psSingleQuoted(QDir::toNativeSeparators(zipPath)),
             psSingleQuoted(QDir::toNativeSeparators(installDir)),
             psSingleQuoted(exeName));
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
    const bool isZip = lowerName.endsWith(QLatin1String(".zip"));
    const bool isMsiBundle = lowerName.endsWith(QLatin1String(".msi"))
        || lowerName.endsWith(QLatin1String(".msix"))
        || lowerName.endsWith(QLatin1String(".msixbundle"));
    if (!isExe && !isZip && !isMsiBundle) {
        if (errorOut)
            *errorOut = QStringLiteral("Unsupported Windows update package format.");
        return false;
    }
    if (dryRun)
        return true;

    if (isExe) {
        const bool launched = QProcess::startDetached(fi.absoluteFilePath(), innoSilentInstallArgs());
        if (!launched) {
            if (errorOut)
                *errorOut = QStringLiteral("Could not launch the Windows update installer.");
            return false;
        }
        if (QCoreApplication::instance()) {
            QMetaObject::invokeMethod(QCoreApplication::instance(), &QCoreApplication::quit,
                                      Qt::QueuedConnection);
        }
        return true;
    }

    if (isZip) {
        QString tempDir = AppPaths::temp();
        if (tempDir.isEmpty())
            tempDir = QDir::tempPath();
        QDir().mkpath(tempDir);
        const QString scriptPath = QDir(tempDir).filePath(QStringLiteral("tp-update-swap.ps1"));
        QFile scriptFile(scriptPath);
        if (!scriptFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            if (errorOut)
                *errorOut = QStringLiteral("Could not stage the Windows zip update helper.");
            return false;
        }
        const QString installDir = QCoreApplication::applicationDirPath();
        const qint64 pid = QCoreApplication::applicationPid();
        const QByteArray scriptBytes = buildWindowsZipSwapScript(
            fi.absoluteFilePath(), installDir, pid).toUtf8();
        if (scriptFile.write(scriptBytes) != scriptBytes.size()) {
            scriptFile.close();
            if (errorOut)
                *errorOut = QStringLiteral("Could not write the Windows zip update helper.");
            return false;
        }
        scriptFile.close();

        const QString sysRoot = qEnvironmentVariable("SystemRoot", QStringLiteral("C:\\Windows"));
        const QString psExe = QDir(sysRoot).filePath(
            QStringLiteral("System32/WindowsPowerShell/v1.0/powershell.exe"));
        const QString program = QFileInfo::exists(psExe) ? psExe : QStringLiteral("powershell.exe");
        const QStringList args = {
            QStringLiteral("-NoProfile"),
            QStringLiteral("-ExecutionPolicy"),
            QStringLiteral("Bypass"),
            QStringLiteral("-WindowStyle"),
            QStringLiteral("Hidden"),
            QStringLiteral("-File"),
            QDir::toNativeSeparators(scriptPath),
        };
        const bool launched = QProcess::startDetached(program, args);
        if (!launched) {
            if (errorOut)
                *errorOut = QStringLiteral("Could not launch the Windows zip update helper.");
            return false;
        }
        if (QCoreApplication::instance()) {
            QMetaObject::invokeMethod(QCoreApplication::instance(), &QCoreApplication::quit,
                                      Qt::QueuedConnection);
        }
        return true;
    }

    const bool launched = QDesktopServices::openUrl(QUrl::fromLocalFile(fi.absoluteFilePath()));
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
