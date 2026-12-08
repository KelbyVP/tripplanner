#include "vision-onnx/OrtSession.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>

#include <mutex>

#ifdef TP_HAS_ORT
#ifdef Q_OS_ANDROID
#include <dlfcn.h>
#endif
#endif

namespace {

QString normalizeResourceOrFilePath(const QString &raw)
{
    QString p = QDir::fromNativeSeparators(raw.trimmed());
    if (p.startsWith(QLatin1String("qrc:/"), Qt::CaseInsensitive))
        p = QLatin1Char(':') + p.mid(4);
    else if (p.startsWith(QLatin1String("qrc:"), Qt::CaseInsensitive))
        p = QStringLiteral(":/") + p.mid(4);
    return p;
}

QString resolveTargetFileName(const QString &normalizedPath, const char *suffix)
{
    if (!normalizedPath.isEmpty()) {
        const QFileInfo fi(normalizedPath);
        if (!fi.fileName().isEmpty() && !fi.baseName().isEmpty())
            return fi.fileName();
    }
    const QString rawSuffix = QDir::fromNativeSeparators(QString::fromUtf8(suffix ? suffix : "").trimmed());
    if (!rawSuffix.isEmpty()) {
        const QFileInfo sfi(rawSuffix);
        if (!sfi.fileName().isEmpty() && !sfi.baseName().isEmpty())
            return sfi.fileName();
    }
    return {};
}

QString relativeSubpathSuffix(const QString &normalizedPath)
{
    QString p = normalizedPath;
    while (p.startsWith(QLatin1String("./")))
        p = p.mid(2);
    if (p.startsWith(QLatin1String(":/")))
        p = p.mid(2);
    while (p.startsWith(QLatin1Char('/')))
        p = p.mid(1);
    if (p.contains(QLatin1Char('/')) && !p.contains(QLatin1Char(':')))
        return QLatin1Char('/') + p;
    return {};
}

} // namespace

QByteArray ortLoadModelBytes(const QString &path, const char *suffix)
{
    const QString directPath = normalizeResourceOrFilePath(path);
    if (!directPath.isEmpty()) {
        QFile file(directPath);
        if (file.open(QIODevice::ReadOnly))
            return file.readAll();
    }

    const QString targetFileName = resolveTargetFileName(directPath, suffix);
    if (targetFileName.isEmpty())
        return {};

    const QString suffixStr = QString::fromUtf8(suffix ? suffix : "");
    const QString subpath = relativeSubpathSuffix(directPath);
    QString firstExactNameHit;
    QString subpathHit;

    QDirIterator it(QStringLiteral(":/"), QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString found = QDir::fromNativeSeparators(it.next());
        if (!suffixStr.isEmpty() && !found.endsWith(suffixStr))
            continue;
        if (QFileInfo(found).fileName() != targetFileName)
            continue;
        if (firstExactNameHit.isEmpty())
            firstExactNameHit = found;
        if (!subpath.isEmpty() && found.endsWith(subpath)) {
            subpathHit = found;
            break;
        }
    }

    const QString chosen = !subpathHit.isEmpty() ? subpathHit : firstExactNameHit;
    if (!chosen.isEmpty()) {
        QFile asset(chosen);
        if (asset.open(QIODevice::ReadOnly))
            return asset.readAll();
    }
    return {};
}

bool ortEnsure()
{
#ifdef TP_HAS_ORT
#ifdef Q_OS_ANDROID
    static bool ready = false;
    static std::once_flag flag;
    std::call_once(flag, []() {
        void *lib = dlopen("libonnxruntime.so", RTLD_NOW);
        if (!lib)
            return;
        using GetApiBaseFn = const OrtApiBase *(*)();
        auto getApiBase = reinterpret_cast<GetApiBaseFn>(dlsym(lib, "OrtGetApiBase"));
        if (!getApiBase)
            return;
        const OrtApiBase *base = getApiBase();
        if (!base || !base->GetApi)
            return;
        const OrtApi *api = base->GetApi(ORT_API_VERSION);
        if (!api)
            return;
        Ort::InitApi(api);
        ready = true;
    });
    return ready;
#else
    return true;
#endif
#else
    return false;
#endif
}

#ifdef TP_HAS_ORT
Ort::SessionOptions ortSessionOpts()
{
    Ort::SessionOptions opts;
    opts.SetIntraOpNumThreads(1);
    opts.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_BASIC);
    return opts;
}
#endif
