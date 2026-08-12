import QtQuick
import TripPlanner

Item {
    id: sync
    property int pendingCount: 0
    property bool popoverOpen: false
    width: Math.max(Theme.targetMin, row.implicitWidth + 16)
    height: Math.max(Theme.targetMin - 8, 40)

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: "transparent"
        border.color: Theme.textSecondary
        border.width: 1
    }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 6
        Text {
            text: "off"
            color: Theme.textSecondary
            font.family: Theme.fontSans
            font.pixelSize: 12
            font.weight: Font.Medium
        }
        Text {
            text: "· " + sync.pendingCount
            color: Theme.textSecondary
            font.family: Theme.fontSans
            font.pixelSize: 12
            font.weight: Font.Medium
        }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: sync.popoverOpen = !sync.popoverOpen
    }

    // Fixed §5.2 popover copy (fixture chrome)
    Rectangle {
        visible: sync.popoverOpen
        width: 220
        height: popCol.implicitHeight + 20
        anchors.top: parent.bottom
        anchors.topMargin: 6
        anchors.horizontalCenter: parent.horizontalCenter
        z: 10
        color: Theme.groundCard
        border.color: Theme.groundRule
        border.width: 1
        radius: 8

        Column {
            id: popCol
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 10
            spacing: 6
            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                text: "Offline. Changes wait on this device."
                color: Theme.textPrimary
                font.family: Theme.fontSans
                font.pixelSize: 14
            }
            Text {
                width: parent.width
                wrapMode: Text.WordWrap
                text: "design fixture - not sync"
                color: Theme.textSecondary
                font.family: Theme.fontSans
                font.pixelSize: 12
            }
        }
    }
}
