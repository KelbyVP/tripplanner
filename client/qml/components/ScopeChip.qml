import QtQuick
import TripPlanner

Item {
    id: chip
    property string label: "Trip"
    property color accent: "#1F5C8B"
    width: row.implicitWidth + 20
    height: Math.max(Theme.targetMin - 8, 40)

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        color: Theme.groundCard
        border.color: Theme.ornament ? Theme.groundRule : Theme.textPrimary
        border.width: 1
    }

    Rectangle {
        width: 4
        height: parent.height - 12
        radius: 2
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        anchors.leftMargin: 8
        color: chip.accent
    }

    Row {
        id: row
        anchors.centerIn: parent
        anchors.horizontalCenterOffset: 4
        spacing: 6
        Text {
            text: chip.label
            color: Theme.textPrimary
            font.family: Theme.fontSans
            font.pixelSize: 14
            font.weight: Font.Medium
        }
    }
}
