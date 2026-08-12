import QtQuick
import TripPlanner

// Offline placeholder — never requests network tiles (K15).
Item {
    id: map
    property real distanceKm: 1.4

    Rectangle {
        anchors.fill: parent
        color: Theme.groundCard
        border.color: Theme.groundRule
        border.width: 1

        Canvas {
            id: grid
            anchors.fill: parent
            onPaint: {
                var ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                ctx.strokeStyle = Theme.groundRule
                ctx.lineWidth = 1
                var step = 24
                for (var x = 0; x < width; x += step) {
                    ctx.beginPath(); ctx.moveTo(x, 0); ctx.lineTo(x, height); ctx.stroke()
                }
                for (var y = 0; y < height; y += step) {
                    ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(width, y); ctx.stroke()
                }
                // you -> pier schematic
                ctx.fillStyle = Theme.accent
                ctx.beginPath(); ctx.arc(width * 0.25, height * 0.65, 6, 0, Math.PI * 2); ctx.fill()
                ctx.beginPath(); ctx.arc(width * 0.78, height * 0.35, 7, 0, Math.PI * 2); ctx.fill()
                ctx.strokeStyle = Theme.textPrimary
                ctx.setLineDash([6, 4])
                ctx.beginPath(); ctx.moveTo(width * 0.25, height * 0.65); ctx.lineTo(width * 0.78, height * 0.35); ctx.stroke()
                ctx.setLineDash([])
            }
        }

        Text {
            anchors.left: parent.left
            anchors.bottom: parent.bottom
            anchors.margins: 10
            text: "you → pier"
            color: Theme.textPrimary
            font.family: Theme.fontSans
            font.pixelSize: 12
        }
        Text {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 10
            text: map.distanceKm.toFixed(1) + " km"
            color: Theme.textPrimary
            font.family: Theme.fontSans
            font.pixelSize: 14
            font.weight: Font.DemiBold
        }
        Text {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: 8
            text: "offline map"
            color: Theme.textSecondary
            font.family: Theme.fontSans
            font.pixelSize: 11
        }
    }

    onWidthChanged: grid.requestPaint()
    onHeightChanged: grid.requestPaint()
    Component.onCompleted: grid.requestPaint()
    Connections {
        target: Theme
        function onSkinIdChanged() { grid.requestPaint() }
    }
}
