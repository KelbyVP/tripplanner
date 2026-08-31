#include "faces/OrtSession.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>

#ifdef TP_HAS_ORT
#ifdef Q_OS_ANDROID
#include <dlfcn.h>
#endif
#endif

QByteArray ortLoadModelBytes(const QString &path, const char *suffix)
{
    QFile file(path);
    if (file.open(QIODevice::ReadOnly))
        return file.readAll();
    QDirIterator it(QStringLiteral(":/"), QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString found = it.next();
        if (!found.endsWith(QLatin1String(suffix)))
            continue;
        QFile asset(found);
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
    static bool tried = false;
    if (tried)
        return ready;
    tried = true;
    void *lib = dlopen("libonnxruntime.so", RTLD_NOW);
    if (!lib)
        return false;
    using GetApiBaseFn = const OrtApiBase *(*)();
    auto getApiBase = reinterpret_cast<GetApiBaseFn>(dlsym(lib, "OrtGetApiBase"));
    if (!getApiBase)
        return false;
    const OrtApiBase *base = getApiBase();
    if (!base || !base->GetApi)
        return false;
    const OrtApi *api = base->GetApi(ORT_API_VERSION);
    if (!api)
        return false;
    Ort::InitApi(api);
    ready = true;
    return true;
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
