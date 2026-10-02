import QtQuick
import TripPlanner.Skin

// Seed is fixed so look-lock captures match.
Canvas {
    id: grain
    opacity: 0.5
    property color light: Skin.grainLight
    property color dark: Skin.grainDark

    function refresh() {
        if (!Skin.startupPaint || grain.width < 2 || grain.height < 2)
            return
        grain.requestPaint()
    }

    onAvailableChanged: grain.refresh()
    onWidthChanged: grain.refresh()
    onHeightChanged: grain.refresh()
    onLightChanged: grain.refresh()
    onDarkChanged: grain.refresh()
    Connections {
        target: Skin
        function onStartupPaintChanged() { grain.refresh() }
    }

    onPaint: {
        let g = getContext("2d")
        g.reset()
        let seed = 20260929
        // MINSTD: the product stays inside the exact range of a double, so
        // the sequence is the same on every machine.
        let rnd = function () {
            seed = (seed * 16807) % 2147483647
            return seed / 2147483647
        }
        for (let i = 0; i < 2600; ++i) {
            g.fillStyle = rnd() > 0.5 ? grain.light : grain.dark
            g.globalAlpha = 0.10 + rnd() * 0.10
            g.fillRect(rnd() * width, rnd() * height, 1.4, 1.4)
        }
    }
}
