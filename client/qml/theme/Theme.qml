pragma Singleton
import QtQuick

// Token facade — geometry knobs unchanged across skins (K4). Paint from SkinController.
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

    function titleFont() { return skinController.titleFont() }
}
