pragma Singleton
import QtQuick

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
}
