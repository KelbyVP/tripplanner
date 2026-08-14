pragma Singleton
import QtQuick

// Geometry, motion, and derived alphas. Colour comes from Skin.
QtObject {
    // The margin rule is a drawn line and carries no text, so it stays soft.
    readonly property color marginRule: Qt.rgba(Skin.penRed.r, Skin.penRed.g, Skin.penRed.b, 0.35)

    // Diary ink at low alpha. It carries no glyph, so contrast_check.py skips it.
    readonly property color scrim: Qt.rgba(Skin.ink.r, Skin.ink.g, Skin.ink.b, 0.42)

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

    readonly property int phoneWidth: 400
    readonly property bool phoneChrome: Qt.platform.os === "android"
}
