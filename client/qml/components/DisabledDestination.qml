import QtQuick
import TripPlanner

Item {
    id: dest
    property string label
    property string pointer

    implicitWidth: 140
    implicitHeight: Theme.targetMin

    Column {
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        spacing: 2
        Text {
            text: dest.label
            color: Theme.textSecondary
            font.family: Theme.fontSans
            font.pixelSize: 16
            opacity: 0.55
        }
        Text {
            text: dest.pointer
            color: Theme.textSecondary
            font.family: Theme.fontSans
            font.pixelSize: 11
            opacity: 0.8
        }
    }

    MouseArea {
        anchors.fill: parent
        enabled: false
    }
}
