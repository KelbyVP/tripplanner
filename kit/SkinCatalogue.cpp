#include "SkinCatalogue.h"

#include <QHash>

// The table is normative and never changes, so it is built once and shared.
// Every shipped screen reads these roles. Programme is the journal palette.
const QVector<SkinTokens> &SkinCatalogue::all()
{
    static const QVector<SkinTokens> skins = [] {
    QVector<SkinTokens> skins;

    // Look-lock default. Hexes are the travel-journal page (Concept E).
    SkinTokens programme;
    programme.id = QStringLiteral("programme");
    programme.name = QStringLiteral("Journal");
    programme.kraft = QColor::fromString("#e8dcc6");
    programme.card = QColor::fromString("#f2e9d6");
    programme.frame = QColor::fromString("#fbf7ec");
    programme.ink = QColor::fromString("#2b2a26");
    programme.muted = QColor::fromString("#5a5347");
    programme.penRed = QColor::fromString("#a3301e");
    programme.stampFill = QColor::fromString("#f2e9d6");
    programme.navy = QColor::fromString("#1f3a5f");
    programme.rule = QColor::fromString("#d6c8ac");
    programme.tape = QColor::fromString("#c9b98e");
    programme.grainLight = QColor::fromString("#ffffff");
    programme.grainDark = QColor::fromString("#8a7b5e");
    programme.ok = QColor::fromString("#2f6b4f");
    programme.warn = QColor::fromString("#8a4b00");
    programme.alert = QColor::fromString("#b3402f");
    skins.push_back(programme);

    // Port: white paper, black ink, blue Leave-by, red critical.
    SkinTokens port;
    port.id = QStringLiteral("port");
    port.name = QStringLiteral("Port");
    port.kraft = QColor::fromString("#ffffff");
    port.card = QColor::fromString("#ffffff");
    port.frame = QColor::fromString("#ffffff");
    port.ink = QColor::fromString("#000000");
    port.muted = QColor::fromString("#000000");
    port.penRed = QColor::fromString("#a31400");
    port.stampFill = QColor::fromString("#ffffff");
    port.navy = QColor::fromString("#00408a");
    port.rule = QColor::fromString("#4a4a4a");
    port.tape = QColor::fromString("#000000");
    port.grainLight = QColor::fromString("#ffffff");
    port.grainDark = QColor::fromString("#000000");
    port.ok = QColor::fromString("#2f6b4f");
    port.warn = QColor::fromString("#8a4b00");
    port.alert = QColor::fromString("#a31400");
    skins.push_back(port);

    // Deck: cool paper. Pen red is a darker rust so the pair on kraft
    // clears 4.5:1. ink is a lifted navy so Leave-by cards sit off the page.
    SkinTokens deck;
    deck.id = QStringLiteral("deck");
    deck.name = QStringLiteral("Deck");
    deck.kraft = QColor::fromString("#e4eaf2");
    deck.card = QColor::fromString("#f7f2e7");
    deck.frame = QColor::fromString("#f7f2e7");
    deck.ink = QColor::fromString("#152a42");
    deck.muted = QColor::fromString("#2a5075");
    deck.penRed = QColor::fromString("#8b2e22");
    deck.stampFill = QColor::fromString("#f7f2e7");
    deck.navy = QColor::fromString("#0b1b2e");
    deck.rule = QColor::fromString("#2a5075");
    deck.tape = QColor::fromString("#dcc189");
    deck.grainLight = QColor::fromString("#f7f2e7");
    deck.grainDark = QColor::fromString("#2a5075");
    deck.ok = QColor::fromString("#2f6b4f");
    deck.warn = QColor::fromString("#8a4b00");
    deck.alert = QColor::fromString("#b3402f");
    skins.push_back(deck);

    // Night ashore: dim warm paper. ink is a lifted navy so Leave-by
    // cards sit off the page.
    SkinTokens night;
    night.id = QStringLiteral("night");
    night.name = QStringLiteral("Night ashore");
    night.kraft = QColor::fromString("#d8d0c4");
    night.card = QColor::fromString("#e4ddd2");
    night.frame = QColor::fromString("#e4ddd2");
    night.ink = QColor::fromString("#141820");
    night.muted = QColor::fromString("#5a5347");
    night.penRed = QColor::fromString("#8a2e1c");
    night.stampFill = QColor::fromString("#e4ddd2");
    night.navy = QColor::fromString("#05070b");
    night.rule = QColor::fromString("#a89f8f");
    night.tape = QColor::fromString("#a89f8f");
    night.grainLight = QColor::fromString("#c9bfae");
    night.grainDark = QColor::fromString("#4a453c");
    night.ok = QColor::fromString("#2f6b4f");
    night.warn = QColor::fromString("#8a4b00");
    night.alert = QColor::fromString("#8a2e1c");
    skins.push_back(night);

    // Chartroom: high-contrast navigational chart palette. Sea ivory ground,
    // crisp white card, deep midnight ink, nautical crimson, brass measuring tape,
    // abyssal navy leave-by ground.
    SkinTokens chartroom;
    chartroom.id = QStringLiteral("chartroom");
    chartroom.name = QStringLiteral("Chartroom");
    chartroom.kraft = QColor::fromString("#f4f1ea");
    chartroom.card = QColor::fromString("#ffffff");
    chartroom.frame = QColor::fromString("#ffffff");
    chartroom.ink = QColor::fromString("#0c1829");
    chartroom.muted = QColor::fromString("#1e324d");
    chartroom.penRed = QColor::fromString("#9e1b1b");
    chartroom.stampFill = QColor::fromString("#f4f1ea");
    chartroom.navy = QColor::fromString("#061325");
    chartroom.rule = QColor::fromString("#5c6b7d");
    chartroom.tape = QColor::fromString("#c29b38");
    chartroom.grainLight = QColor::fromString("#ffffff");
    chartroom.grainDark = QColor::fromString("#0c1829");
    chartroom.ok = QColor::fromString("#1e6b42");
    chartroom.warn = QColor::fromString("#8a4b00");
    chartroom.alert = QColor::fromString("#a8201a");
    skins.push_back(chartroom);

    return skins;
    }();
    return skins;
}

namespace {

const QHash<QString, int> &indexById()
{
    static const QHash<QString, int> index = [] {
        QHash<QString, int> index;
        const QVector<SkinTokens> &skins = SkinCatalogue::all();
        for (int i = 0; i < skins.size(); ++i)
            index.insert(skins.at(i).id, i);
        return index;
    }();
    return index;
}

} // namespace

SkinTokens SkinCatalogue::byId(const QString &id)
{
    const QVector<SkinTokens> &skins = all();
    const auto it = indexById().constFind(id);
    if (it == indexById().cend())
        return skins.first();
    return skins.at(*it);
}

QStringList SkinCatalogue::ids()
{
    QStringList out;
    for (const SkinTokens &skin : all())
        out.push_back(skin.id);
    return out;
}
