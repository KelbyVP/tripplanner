import QtQuick
import TripPlanner

Rectangle {
    id: pop
    property var rows: []
    width: 260
    height: col.implicitHeight + 24
    radius: 8
    color: Theme.bridgeGround
    border.color: Theme.bridgeAccent
    border.width: 1
    z: 20

    Column {
        id: col
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        spacing: 6

        Repeater {
            model: pop.rows
            delegate: Row {
                width: col.width
                spacing: 8
                Text {
                    width: parent.width - 72
                    text: modelData.label
                    color: Theme.bridgeText
                    font.family: Theme.fontSans
                    font.pixelSize: 14
                }
                Text {
                    width: 64
                    horizontalAlignment: Text.AlignRight
                    text: modelData.value
                    color: Theme.bridgeText
                    font.family: Theme.fontSans
                    font.pixelSize: 14
                    font.weight: Font.DemiBold
                }
            }
        }

        Text {
            width: col.width
            wrapMode: Text.WordWrap
            text: "design fixture - not sync"
            color: Theme.textSecondary
            font.family: Theme.fontSans
            font.pixelSize: 11
            opacity: 0.8
        }
    }
}
