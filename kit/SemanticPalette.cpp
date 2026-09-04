#include "SemanticPalette.h"

#include <QHash>

namespace {

using TokenOf = QColor (*)(const SkinTokens &);

// One table. A state is a row; a role is the token it reads. The two derived
// alphas are rows like any other, so nothing outside this file writes
// Qt.rgba() over a skin token.
const QHash<QString, TokenOf> &table()
{
    static const QHash<QString, TokenOf> rows = {
        // Raw roles, so a screen that wants the ground can ask for it by name.
        {QStringLiteral("kraft"), [](const SkinTokens &t) { return t.kraft; }},
        {QStringLiteral("card"), [](const SkinTokens &t) { return t.card; }},
        {QStringLiteral("frame"), [](const SkinTokens &t) { return t.frame; }},
        {QStringLiteral("ink"), [](const SkinTokens &t) { return t.ink; }},
        {QStringLiteral("muted"), [](const SkinTokens &t) { return t.muted; }},
        {QStringLiteral("penRed"), [](const SkinTokens &t) { return t.penRed; }},
        {QStringLiteral("stampFill"), [](const SkinTokens &t) { return t.stampFill; }},
        {QStringLiteral("navy"), [](const SkinTokens &t) { return t.navy; }},
        {QStringLiteral("rule"), [](const SkinTokens &t) { return t.rule; }},
        {QStringLiteral("tape"), [](const SkinTokens &t) { return t.tape; }},
        {QStringLiteral("grainLight"), [](const SkinTokens &t) { return t.grainLight; }},
        {QStringLiteral("grainDark"), [](const SkinTokens &t) { return t.grainDark; }},
        {QStringLiteral("ok"), [](const SkinTokens &t) { return t.ok; }},
        {QStringLiteral("warn"), [](const SkinTokens &t) { return t.warn; }},
        {QStringLiteral("alert"), [](const SkinTokens &t) { return t.alert; }},

        // Brief 14 K11. A traveler still ashore behind the party.
        {QStringLiteral("groupBehind"), [](const SkinTokens &t) { return t.warn; }},
        {QStringLiteral("groupWithParty"), [](const SkinTokens &t) { return t.navy; }},

        // Brief 11 K10. The one row of the day that carries a consequence.
        {QStringLiteral("diaryCritical"), [](const SkinTokens &t) { return t.penRed; }},
        {QStringLiteral("diaryOrdinary"), [](const SkinTokens &t) { return t.navy; }},

        // The nav bar's four states. `dark` is the leave-by ground.
        {QStringLiteral("navSelected"), [](const SkinTokens &t) { return t.penRed; }},
        {QStringLiteral("navUnselected"), [](const SkinTokens &t) { return t.navy; }},
        {QStringLiteral("navSelectedDark"), [](const SkinTokens &t) { return t.frame; }},
        {QStringLiteral("navUnselectedDark"), [](const SkinTokens &t) { return t.card; }},

        // Derived alphas. Both carry no glyph, so contrast_check.py skips them
        // and the alpha is stated here rather than in a QML expression.
        {QStringLiteral("marginRule"),
         [](const SkinTokens &t) {
             return QColor::fromRgbF(t.penRed.redF(), t.penRed.greenF(),
                                     t.penRed.blueF(), 0.35);
         }},
        {QStringLiteral("scrim"),
         [](const SkinTokens &t) {
             return QColor::fromRgbF(t.ink.redF(), t.ink.greenF(), t.ink.blueF(),
                                     0.42);
         }},
    };
    return rows;
}

} // namespace

QStringList SemanticPalette::states()
{
    QStringList names = table().keys();
    names.sort();
    return names;
}

QColor SemanticPalette::colorFor(const SkinTokens &tokens, const QString &state)
{
    const auto row = table().constFind(state);
    if (row == table().constEnd())
        return tokens.ink;
    return (*row)(tokens);
}

QColor SemanticPalette::navInk(const SkinTokens &tokens, bool selected, bool dark)
{
    if (selected) {
        return colorFor(tokens, dark ? QStringLiteral("navSelectedDark")
                                     : QStringLiteral("navSelected"));
    }
    return colorFor(tokens, dark ? QStringLiteral("navUnselectedDark")
                                 : QStringLiteral("navUnselected"));
}
