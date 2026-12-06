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
        // The same row's name and meridiem. Step 3.11 moved the clock and left
        // these two behind, so the diary still answered the question in three
        // places; the review of that step brought them here.
        {QStringLiteral("diaryCriticalName"), [](const SkinTokens &t) { return t.penRed; }},
        {QStringLiteral("diaryOrdinaryName"), [](const SkinTokens &t) { return t.ink; }},
        {QStringLiteral("diaryCriticalMeridiem"), [](const SkinTokens &t) { return t.penRed; }},
        {QStringLiteral("diaryOrdinaryMeridiem"), [](const SkinTokens &t) { return t.muted; }},

        // The nav bar's four states. `dark` is the leave-by ground.
        {QStringLiteral("navSelected"), [](const SkinTokens &t) { return t.penRed; }},
        {QStringLiteral("navUnselected"), [](const SkinTokens &t) { return t.navy; }},
        {QStringLiteral("navSelectedDark"), [](const SkinTokens &t) { return t.frame; }},
        {QStringLiteral("navUnselectedDark"), [](const SkinTokens &t) { return t.card; }},

        // app-spec 4.2. The persistent frame's two grounds and their inks.
        {QStringLiteral("frameInk"), [](const SkinTokens &t) { return t.navy; }},
        {QStringLiteral("frameInkDark"), [](const SkinTokens &t) { return t.card; }},
        {QStringLiteral("frameGround"), [](const SkinTokens &t) { return t.kraft; }},
        {QStringLiteral("frameGroundDark"), [](const SkinTokens &t) { return t.navy; }},

        // app-spec 5.2's status strip.
        {QStringLiteral("frameStatus"), [](const SkinTokens &t) { return t.penRed; }},
        // penRed is the alert ink on paper, and on the navy ground it is
        // 1.00:1 in Plain and never clears 2.4:1 in any skin. The strip's
        // urgency is that it is drawn at all, so on navy it takes the ink that
        // reads there - the same one the rest of the dark frame uses.
        {QStringLiteral("frameStatusDark"), [](const SkinTokens &t) { return t.card; }},

        // Defect D-8. Ten QML sites picked one of two RAW roles from a state
        // with a ternary, which is the gap S6 split wearing a QML expression -
        // the C++ sweep had refused exactly that shape since step 3.11, and the
        // QML sweep only ever refused Qt.rgba / darker / lighter / tint. A
        // screen may still ask a condition WHICH STATE it is in; the token
        // behind each state is decided here.

        // app-spec 4.2's shell. On a phone the shell fills the screen, so its
        // surround is the page ground and it draws no edge; on a desktop the
        // surround is the letterbox behind the phone-shaped frame.
        {QStringLiteral("shellSurround"), [](const SkinTokens &t) { return t.navy; }},
        {QStringLiteral("shellSurroundPhone"),
         [](const SkinTokens &t) { return t.kraft; }},
        {QStringLiteral("shellEdge"), [](const SkinTokens &t) { return t.ink; }},
        {QStringLiteral("shellEdgePhone"),
         [](const SkinTokens &) { return QColor(Qt::transparent); }},

        // The nav bar's ground and edge, on the two grounds its four inks
        // already answer for.
        {QStringLiteral("navGround"), [](const SkinTokens &t) { return t.kraft; }},
        {QStringLiteral("navGroundDark"), [](const SkinTokens &t) { return t.navy; }},
        {QStringLiteral("navEdge"), [](const SkinTokens &t) { return t.rule; }},
        {QStringLiteral("navEdgeDark"), [](const SkinTokens &t) { return t.ink; }},

        // The camera's mode and quality choosers, over the viewfinder.
        {QStringLiteral("cameraChoiceOn"), [](const SkinTokens &t) { return t.kraft; }},
        {QStringLiteral("cameraChoiceOff"), [](const SkinTokens &t) { return t.rule; }},

        // Choice / tab selectors on cards (e.g. currency rail).
        {QStringLiteral("tabChoiceOn"), [](const SkinTokens &t) { return t.ink; }},
        {QStringLiteral("tabChoiceOff"), [](const SkinTokens &t) { return t.kraft; }},
        {QStringLiteral("tabChoiceOnText"), [](const SkinTokens &t) { return t.kraft; }},
        {QStringLiteral("tabChoiceOffText"), [](const SkinTokens &t) { return t.ink; }},

        // The capture bar's buttons, at rest and held down.
        {QStringLiteral("captureButton"), [](const SkinTokens &t) { return t.card; }},
        {QStringLiteral("captureButtonDown"),
         [](const SkinTokens &t) { return t.rule; }},

        // The shutter and the In Town chips name a state. The colours are the
        // same roles the screens used to pick in a ternary.
        {QStringLiteral("shutterLive"), [](const SkinTokens &t) { return t.navy; }},
        {QStringLiteral("shutterRest"), [](const SkinTokens &t) { return t.kraft; }},
        {QStringLiteral("shutterLiveEdge"), [](const SkinTokens &t) { return t.kraft; }},
        {QStringLiteral("shutterRestEdge"), [](const SkinTokens &t) { return t.navy; }},
        {QStringLiteral("intownSelected"), [](const SkinTokens &t) { return t.kraft; }},
        {QStringLiteral("intownIdle"), [](const SkinTokens &t) { return t.card; }},
        {QStringLiteral("intownSelectedEdge"), [](const SkinTokens &t) { return t.ink; }},
        {QStringLiteral("intownIdleEdge"), [](const SkinTokens &t) { return t.rule; }},
        {QStringLiteral("intownRankedEdge"), [](const SkinTokens &t) { return t.navy; }},
        {QStringLiteral("intownTooFar"), [](const SkinTokens &t) { return t.penRed; }},
        {QStringLiteral("intownFit"), [](const SkinTokens &t) { return t.muted; }},

        // Action and flight lookup button states.
        {QStringLiteral("actionButtonOn"), [](const SkinTokens &t) { return t.navy; }},
        {QStringLiteral("actionButtonOff"), [](const SkinTokens &t) { return t.kraft; }},
        {QStringLiteral("actionButtonOnText"), [](const SkinTokens &t) { return t.frame; }},
        {QStringLiteral("actionButtonOffText"), [](const SkinTokens &t) { return t.ink; }},

        // Flight route map pin states.
        {QStringLiteral("routePinFinal"), [](const SkinTokens &t) { return t.navy; }},
        {QStringLiteral("routePinWay"), [](const SkinTokens &t) { return t.card; }},
        {QStringLiteral("routePinFinalDot"), [](const SkinTokens &t) { return t.frame; }},
        {QStringLiteral("routePinWayDot"), [](const SkinTokens &t) { return t.navy; }},

        // Brief 22 K5. The luggage balance bars: roomy, near the limit
        // (90 percent), and over it. States, not raw roles, so the readiness
        // screen picks a state the same way every other screen does.
        {QStringLiteral("luggageRoomy"), [](const SkinTokens &t) { return t.navy; }},
        {QStringLiteral("luggageNear"), [](const SkinTokens &t) { return t.warn; }},
        {QStringLiteral("luggageOver"), [](const SkinTokens &t) { return t.alert; }},

        // memories-layout-1002. The Memories take row's Talk cell is a stop
        // control while a take records: a colour-blind-safe amber ground with
        // the page ink on it, and the navy pill with kraft text at rest. The
        // amber is fixed, not a skin token - it names the recording state, so
        // it is decided here like every other state. The filter chips are a
        // navy fill with kraft text when selected and full-strength ink when
        // not, and the bin's can strokes the colour-blind-safe vermilion.
        {QStringLiteral("talkLive"),
         [](const SkinTokens &) { return QColor::fromString("#e69f00"); }},
        {QStringLiteral("talkRest"), [](const SkinTokens &t) { return t.navy; }},
        {QStringLiteral("talkLiveText"), [](const SkinTokens &t) { return t.ink; }},
        {QStringLiteral("talkRestText"), [](const SkinTokens &t) { return t.kraft; }},
        {QStringLiteral("memoriesFilterOnText"),
         [](const SkinTokens &t) { return t.kraft; }},
        {QStringLiteral("memoriesFilterOffText"),
         [](const SkinTokens &t) { return t.ink; }},
        {QStringLiteral("binCanStroke"),
         [](const SkinTokens &) { return QColor::fromString("#d73027"); }},

        // The emergency sheet's Dial button: a primary number is the alert
        // action (penRed ground, frame text); a secondary number stays a
        // quiet card. The token behind each state is decided here, not in
        // the sheet's ternary.
        {QStringLiteral("emergencyDialOn"), [](const SkinTokens &t) { return t.penRed; }},
        {QStringLiteral("emergencyDialOff"), [](const SkinTokens &t) { return t.card; }},
        {QStringLiteral("emergencyDialOnEdge"), [](const SkinTokens &t) { return t.penRed; }},
        {QStringLiteral("emergencyDialOffEdge"), [](const SkinTokens &t) { return t.rule; }},
        {QStringLiteral("emergencyDialOnText"), [](const SkinTokens &t) { return t.frame; }},
        {QStringLiteral("emergencyDialOffText"), [](const SkinTokens &t) { return t.ink; }},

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

QColor SemanticPalette::frameInk(const SkinTokens &tokens, bool dark)
{
    return colorFor(tokens, dark ? QStringLiteral("frameInkDark")
                                 : QStringLiteral("frameInk"));
}

QColor SemanticPalette::frameGround(const SkinTokens &tokens, bool dark)
{
    return colorFor(tokens, dark ? QStringLiteral("frameGroundDark")
                                 : QStringLiteral("frameGround"));
}

QColor SemanticPalette::frameStatusInk(const SkinTokens &tokens, bool dark)
{
    return colorFor(tokens, dark ? QStringLiteral("frameStatusDark")
                                 : QStringLiteral("frameStatus"));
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
