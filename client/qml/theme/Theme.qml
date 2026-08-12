pragma Singleton
import QtQuick

// Jill visual language tokens + skin façade (Brief 06 retarget).
QtObject {
    id: theme

    readonly property string skinId: skinController.skinId
    readonly property string skinName: skinController.skinName

    readonly property color ground: skinController.ground
    readonly property color groundCard: skinController.groundCard
    readonly property color groundRule: skinController.groundRule
    readonly property color textPrimary: skinController.textPrimary
    readonly property color textSecondary: skinController.textSecondary
    readonly property color accent: skinController.accent
    readonly property color bridgeGround: skinController.bridgeGround
    readonly property color bridgeText: skinController.bridgeText
    readonly property color bridgeAccent: skinController.bridgeAccent
    readonly property color warn: skinController.warn
    readonly property color alert: skinController.alert
    readonly property color ok: skinController.ok
    readonly property color info: skinController.info
    readonly property color scopeAccent: skinController.scopeAccent

    readonly property bool ornament: skinController.ornament
    readonly property bool useSerif: skinController.useSerif
    readonly property int bodySize: skinController.bodySize
    readonly property int bodyWeight: skinController.bodyWeight
    readonly property int targetMin: skinController.targetMin
    readonly property real radiusCard: skinController.radiusCard
    readonly property real hairline: skinController.hairline

    readonly property string fontSerif: skinController.fontSerif
    readonly property string fontSans: skinController.fontSans

    // Jill palette (screens.html) — used by Today / Leave-by / nav
    readonly property color jillGround: "#fff8f0"
    readonly property color jillInk: "#1b3a4b"
    readonly property color jillMuted: "#6b7c86"
    readonly property color jillMuted2: "#5a6a75"
    readonly property color jillTeal: "#0d7377"
    readonly property color jillTealEnd: "#14919b"
    readonly property color jillCoral: "#e85a4f"
    readonly property color jillCoralEnd: "#f28482"
    readonly property color jillGold: "#f4a261"
    readonly property color jillGoldEnd: "#e9c46a"
    readonly property color jillSoftCoral: "#fde8e6"
    readonly property color jillSoft: "#e8f4f4"
    readonly property color jillSoftGold: "#fff3e0"
    readonly property color jillNavy: "#1b3a4b"
    readonly property color jillNavyCard: "#264653"
    readonly property color jillNavMuted: "#8a9aa3"
    readonly property color jillNavBorder: "#eee5d9"
    readonly property color jillDesktopWash: "#f3f0eb"
    readonly property color jillOkDot: "#2a9d8f"
    readonly property color jillWarnDot: "#e9c46a"
    readonly property color jillAlertDot: "#e76f51"
    readonly property color jillLive: "#a8dadc"
    readonly property int phoneWidth: 400

    function titleFont() { return skinController.titleFont() }
}
