#include "Fonts.h"

#include <QFontDatabase>
#include <QString>

namespace {

const char *const kBundledFonts[] = {
    ":/qt/qml/TripPlanner/assets/fonts/SourceSerif4-Regular.otf",
    ":/qt/qml/TripPlanner/assets/fonts/SourceSerif4-Semibold.otf",
    ":/qt/qml/TripPlanner/assets/fonts/SourceSerif4-Bold.otf",
    ":/qt/qml/TripPlanner/assets/fonts/Inter-Regular.ttf",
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

bool loadBundledFonts(QStringList *failed)
{
    QStringList paths;
    for (const char *path : kBundledFonts)
        paths.push_back(QString::fromLatin1(path));
    return loadFonts(paths, failed);
}

bool journalFamiliesPresent()
{
    const QStringList families = QFontDatabase::families();
    return families.contains(QLatin1String("Source Serif 4"))
        && families.contains(QLatin1String("Inter"))
        && families.contains(QLatin1String("Dancing Script"));
}
