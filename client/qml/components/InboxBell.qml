import QtQuick
import TripPlanner

Item {
    id: bell
    property int unread: 0
    width: 40
    height: 40

    Text {
        anchors.centerIn: parent
        text: "🔔"
        font.pixelSize: 18
    }

    Rectangle {
        visible: bell.unread > 0
        anchors.right: parent.right
        anchors.top: parent.top
        width: 18
        height: 18
        radius: 9
        color: Theme.alert
        Text {
            anchors.centerIn: parent
            text: bell.unread
            color: "#FFFFFF"
            font.pixelSize: 10
            font.family: Theme.fontSans
        }
    }
}
