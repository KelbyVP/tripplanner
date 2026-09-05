pragma Singleton
import QtQuick
import TripPlanner.Skin

// Geometry and motion. TDD 01 6.4.10 / gap S6: this file resolves no colour
// at all now. The two derived alphas it used to compose - the soft margin rule
// and the sheet scrim - are rows in SemanticPalette, reachable as
// Skin.marginRule and Skin.scrim.
QtObject {
    readonly property int pageMargin: 14
    readonly property int pageInset: 20
    readonly property int cueInset: 20
    readonly property int leaveByInset: 18
    readonly property int leaveByCardInset: 14
    readonly property real polaroidWidthRatio: 0.835
    readonly property int stampWidth: 132
    readonly property int stampHeight: 80
    readonly property int stampInnerInset: 10
    readonly property int ruleX: 100
    readonly property int gutter: 14

    readonly property int diaryRowHeight: 72
    readonly property int diaryCriticalRowHeight: 98
    readonly property int diaryHeadDateOnly: 34
    readonly property int diaryHeadWithAshore: 52

    readonly property int sheetOpenDuration: 280
    readonly property int sheetCloseDuration: 230
    readonly property int sheetOpenEasing: Easing.OutCubic
    readonly property int sheetCloseEasing: Easing.InCubic
    readonly property int sheetScrimDuration: sheetOpenDuration
    readonly property real sheetFadeStart: 0.35

    // The width of the device card the desktop preview draws around the
    // compact shell. Geometry, so it stays here. Which chrome to draw is
    // Viewport's question, and whether a camera exists is Platform's.
    readonly property int phoneWidth: 400

    // app-spec 2.3 / gap S31 / defect D-7. Every shipped font size goes
    // through here, so the user's text scale reaches the screen.
    //
    // This is the only home of the product. LayoutService used to carry an
    // sp() of its own, but a Q_INVOKABLE reads its members directly and QML
    // captures nothing, so `Viewport.sp(14)` bound once and never moved again
    // - no screen could call it, and defect D-9 deleted it. This body reads
    // `Viewport.density` and `Viewport.textScale` as properties, which is what
    // makes every `font.pixelSize: Theme.sp(n)` a live binding on
    // metricsChanged and textScaleChanged. The 200 percent clamp stays in C++,
    // in LayoutService::setTextScale.
    function sp(units) {
        return units * Viewport.density * Viewport.textScale
    }
}
