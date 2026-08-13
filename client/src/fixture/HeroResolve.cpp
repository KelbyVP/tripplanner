#include "HeroResolve.h"

#include <QFile>

namespace {

const char *const kArtworkRoot = ":/qt/qml/TripPlanner/assets/artwork/";
const char *const kPlateRoot = ":/qt/qml/TripPlanner/assets/placeholders/";

bool qrcExists(const char *root, const QString &file)
{
    return !file.isEmpty() && QFile::exists(QLatin1String(root) + file);
}

} // namespace

HeroRef resolveHero(const TripData &trip, const QHash<QString, ArtworkEntry> &manifest)
{
    if (!trip.artworkKey.isEmpty()) {
        const ArtworkEntry entry = manifest.value(trip.artworkKey);
        if (qrcExists(kArtworkRoot, entry.file))
            return {HeroTier::Artwork, QStringLiteral("artwork/") + entry.file};
    }

    if (!trip.dayKind.isEmpty()) {
        const QString file = QStringLiteral("plate_") + trip.dayKind
            + QStringLiteral(".webp");
        if (qrcExists(kPlateRoot, file))
            return {HeroTier::Plate, QStringLiteral("placeholders/") + file};
    }
    return {};
}
