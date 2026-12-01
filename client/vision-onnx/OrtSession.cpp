#include "vision-onnx/OrtSession.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>

#include <mutex>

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
