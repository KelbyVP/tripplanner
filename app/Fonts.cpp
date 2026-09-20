#include "Fonts.h"

#include <QCoreApplication>
#include <QFile>
#include <QFontDatabase>
#include <QMetaObject>
#include <QString>
#include <QThreadPool>

namespace {

const char *const kSplashFont = ":/qt/qml/TripPlanner/assets/fonts/Inter-Regular.ttf";

const char *const kRemainingFonts[] = {
    ":/qt/qml/TripPlanner/assets/fonts/SourceSerif4-Regular.otf",
    ":/qt/qml/TripPlanner/assets/fonts/SourceSerif4-Semibold.otf",
    ":/qt/qml/TripPlanner/assets/fonts/SourceSerif4-Bold.otf",
    ":/qt/qml/TripPlanner/assets/fonts/Inter-Medium.ttf",
    ":/qt/qml/TripPlanner/assets/fonts/Inter-SemiBold.ttf",
    ":/qt/qml/TripPlanner/assets/fonts/Inter-Italic.ttf",
    ":/qt/qml/TripPlanner/assets/fonts/DancingScript-Regular.ttf",
};

} // namespace

bool loadFonts(const QStringList &paths, QStringList *failed)
{
    bool ok = true;
    for (const QString &path : paths) {
        if (QFontDatabase::addApplicationFont(path) == -1) {
            if (failed)
                failed->push_back(path);
            ok = false;
        }
    }
    return ok;
}

bool loadSplashFont(QStringList *failed)
{
    return loadFonts({QString::fromLatin1(kSplashFont)}, failed);
}

bool loadBundledFonts(QStringList *failed)
{
    QStringList paths = {QString::fromLatin1(kSplashFont)};
    for (const char *path : kRemainingFonts)
        paths.push_back(QString::fromLatin1(path));
    return loadFonts(paths, failed);
}

void loadRemainingFontsAsync(std::function<void(bool ok)> onDone)
{
    QThreadPool::globalInstance()->start([onDone]() {
        QVector<QByteArray> fontBytes;
        for (const char *path : kRemainingFonts) {
            QFile f(QString::fromLatin1(path));
            if (f.open(QIODevice::ReadOnly)) {
                fontBytes.push_back(f.readAll());
            }
        }
        QMetaObject::invokeMethod(qApp, [fontBytes = std::move(fontBytes), onDone]() {
            bool allOk = true;
            for (const auto &data : fontBytes) {
                if (QFontDatabase::addApplicationFontFromData(data) == -1) {
                    allOk = false;
                }
            }
            if (onDone) {
                onDone(allOk);
            }
        }, Qt::QueuedConnection);
    });
}

bool journalFamiliesPresent()
{
    const QStringList families = QFontDatabase::families();
    return families.contains(QLatin1String("Source Serif 4"))
        && families.contains(QLatin1String("Inter"))
        && families.contains(QLatin1String("Dancing Script"));
}
