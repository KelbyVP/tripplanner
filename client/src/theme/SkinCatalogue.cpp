#include "SkinCatalogue.h"

QVector<SkinTokens> SkinCatalogue::all()
{
    QVector<SkinTokens> skins;

    // Programme default retargeted to Jill cream / screens.html palette
    SkinTokens programme;
    programme.id = QStringLiteral("programme");
    programme.name = QStringLiteral("Jill");
    programme.ground = QStringLiteral("#fff8f0");
    programme.groundCard = QStringLiteral("#ffffff");
    programme.groundRule = QStringLiteral("#eee5d9");
    programme.textPrimary = QStringLiteral("#1b3a4b");
    programme.textSecondary = QStringLiteral("#455a64");
    programme.accent = QStringLiteral("#0d7377");
    programme.bridgeGround = QStringLiteral("#1b3a4b");
    programme.bridgeText = QStringLiteral("#ffffff");
    programme.bridgeAccent = QStringLiteral("#e9c46a");
    programme.warn = QStringLiteral("#e9c46a");
    programme.alert = QStringLiteral("#e85a4f");
    programme.ok = QStringLiteral("#2a9d8f");
    programme.info = QStringLiteral("#14919b");
    programme.ornament = false;
    programme.useSerif = false;
    programme.bodySize = 14;
    programme.bodyWeight = 400;
    programme.targetMin = 48;
    skins.push_back(programme);

    SkinTokens port;
    port.id = QStringLiteral("port");
    port.name = QStringLiteral("Port");
    port.ground = QStringLiteral("#FFFFFF");
    port.groundCard = QStringLiteral("#FFFFFF");
    port.groundRule = QStringLiteral("#000000");
    port.textPrimary = QStringLiteral("#000000");
    port.textSecondary = QStringLiteral("#000000");
    port.accent = QStringLiteral("#00408A");
    port.bridgeGround = QStringLiteral("#FFFFFF");
    port.bridgeText = QStringLiteral("#000000");
    port.bridgeAccent = QStringLiteral("#A31400");
    port.warn = QStringLiteral("#A31400");
    port.alert = QStringLiteral("#A31400");
    port.ok = QStringLiteral("#00408A");
    port.info = QStringLiteral("#00408A");
    port.ornament = false;
    port.useSerif = false;
    port.bodySize = 18;
    port.bodyWeight = 500;
    port.targetMin = 56;
    skins.push_back(port);

    SkinTokens deck;
    deck.id = QStringLiteral("deck");
    deck.name = QStringLiteral("Deck");
    deck.ground = QStringLiteral("#0B1B2E");
    deck.groundCard = QStringLiteral("#12283F");
    deck.groundRule = QStringLiteral("#2A5075");
    deck.textPrimary = QStringLiteral("#F7F2E7");
    deck.textSecondary = QStringLiteral("#DCC189");
    deck.accent = QStringLiteral("#DCC189");
    deck.bridgeGround = QStringLiteral("#0B1B2E");
    deck.bridgeText = QStringLiteral("#F7F2E7");
    deck.bridgeAccent = QStringLiteral("#DCC189");
    deck.warn = QStringLiteral("#C57B1E");
    deck.alert = QStringLiteral("#B3402F");
    deck.ok = QStringLiteral("#2F6B4F");
    deck.info = QStringLiteral("#2D6180");
    deck.ornament = true;
    deck.useSerif = true;
    deck.bodySize = 16;
    deck.bodyWeight = 400;
    deck.targetMin = 48;
    skins.push_back(deck);

    SkinTokens night;
    night.id = QStringLiteral("night");
    night.name = QStringLiteral("Night ashore");
    night.ground = QStringLiteral("#05070B");
    night.groundCard = QStringLiteral("#0A0D12");
    night.groundRule = QStringLiteral("#2A241C");
    night.textPrimary = QStringLiteral("#C9BFAE");
    night.textSecondary = QStringLiteral("#A89F8F");
    night.accent = QStringLiteral("#B34A2F");
    night.bridgeGround = QStringLiteral("#05070B");
    night.bridgeText = QStringLiteral("#C9BFAE");
    night.bridgeAccent = QStringLiteral("#B34A2F");
    night.warn = QStringLiteral("#B34A2F");
    night.alert = QStringLiteral("#B34A2F");
    night.ok = QStringLiteral("#8A7A62");
    night.info = QStringLiteral("#8A7A62");
    night.ornament = false;
    night.useSerif = false;
    night.bodySize = 16;
    night.bodyWeight = 400;
    night.targetMin = 48;
    skins.push_back(night);

    SkinTokens plain;
    plain.id = QStringLiteral("plain");
    plain.name = QStringLiteral("Plain");
    plain.ground = QStringLiteral("#FFFFFF");
    plain.groundCard = QStringLiteral("#FFFFFF");
    plain.groundRule = QStringLiteral("#000000");
    plain.textPrimary = QStringLiteral("#000000");
    plain.textSecondary = QStringLiteral("#000000");
    plain.accent = QStringLiteral("#000000");
    plain.bridgeGround = QStringLiteral("#FFFFFF");
    plain.bridgeText = QStringLiteral("#000000");
    plain.bridgeAccent = QStringLiteral("#000000");
    plain.warn = QStringLiteral("#000000");
    plain.alert = QStringLiteral("#000000");
    plain.ok = QStringLiteral("#000000");
    plain.info = QStringLiteral("#000000");
    plain.ornament = false;
    plain.useSerif = false;
    plain.bodySize = 16;
    plain.bodyWeight = 400;
    plain.targetMin = 48;
    skins.push_back(plain);

    return skins;
}

SkinTokens SkinCatalogue::byId(const QString &id)
{
    for (const auto &s : all()) {
        if (s.id == id)
            return s;
    }
    return all().first();
}

QStringList SkinCatalogue::ids()
{
    QStringList out;
    for (const auto &s : all())
        out.push_back(s.id);
    return out;
}

QVariantMap SkinCatalogue::toVariantMap(const SkinTokens &t)
{
    return QVariantMap{
        {QStringLiteral("id"), t.id},
        {QStringLiteral("name"), t.name},
        {QStringLiteral("ground"), t.ground},
        {QStringLiteral("accent"), t.accent},
        {QStringLiteral("ornament"), t.ornament},
    };
}
