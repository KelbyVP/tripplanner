pragma Singleton
import QtQuick

// Programme skin tokens for PR1. PR2 replaces with SkinCatalogue-driven tokens.
QtObject {
    id: theme

    readonly property string skinId: "programme"
    readonly property string skinName: "Programme"

    readonly property color ground: "#FAF6EE"
    readonly property color groundCard: "#F2EADA"
    readonly property color groundRule: "#E0D3BC"
    readonly property color textPrimary: "#14202C"
    readonly property color textSecondary: "#4A5A6B"
    readonly property color accent: "#C19A4B"
    readonly property color bridgeGround: "#0B1B2E"
    readonly property color bridgeText: "#F7F2E7"
    readonly property color bridgeAccent: "#DCC189"
    readonly property color warn: "#C57B1E"
    readonly property color alert: "#B3402F"
    readonly property color ok: "#2F6B4F"
    readonly property color info: "#2D6180"
    readonly property color scopeAccent: "#1F5C8B"

    readonly property bool ornament: true
    readonly property bool useSerif: true
    readonly property int bodySize: 16
    readonly property int bodyWeight: 400
    readonly property int targetMin: 48
    readonly property real radiusCard: 12
    readonly property real hairline: 1

    readonly property string fontSerif: "Source Serif 4"
    readonly property string fontSans: "Inter"

    function titleFont() { return useSerif ? fontSerif : fontSans }
}
