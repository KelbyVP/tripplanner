import QtQuick
import TripPlanner

// Icon-only import control. Permission and duplicate strings ride Capture.toast.
Item {
    id: sheet
    objectName: "importSheet"
    width: 48
    height: 48

    MouseArea {
        anchors.fill: parent
        onClicked: Capture.requestImport()

        Rectangle {
            anchors.fill: parent
            radius: 8
            color: Skin.card
            border.width: 1
            border.color: Skin.navy

            Rectangle {
                width: 2
                height: 12
                anchors.horizontalCenter: parent.horizontalCenter
                y: 10
                color: Skin.ink
            }
            Rectangle {
                width: 14
                height: 2
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 10
                color: Skin.ink
            }
        }
    }
}
