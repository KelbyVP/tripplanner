#pragma once

#include <QHash>
#include <QString>

#include "TripData.h"

/// K19 hero: Approved artwork, then the day-kind plate, then empty.
enum class HeroTier { Empty, Artwork, Plate };

/// Path relative to the assets root. Empty when the tier is Empty.
struct HeroRef {
    HeroTier tier{HeroTier::Empty};
    QString relativePath;
};

/// Picks the K19 tier. Only a file under qrc assets/ is loadable.
HeroRef resolveHero(const TripData &trip, const QHash<QString, ArtworkEntry> &manifest);
