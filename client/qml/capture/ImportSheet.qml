pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

// Overlay sheet. The picker lives in C++; this only hosts the action.
Item {
    id: sheet
    objectName: "importSheet"

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    Text {
        id: close
        objectName: "importClose"
        anchors.left: parent.left
        anchors.leftMargin: Theme.pageInset
        y: 8
        text: "Close"
        color: Skin.ink
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
        font.weight: Font.DemiBold
        MouseArea {
            anchors.fill: parent
            anchors.margins: -8
            onClicked: Capture.closeImport()
        }
    }

    Text {
        objectName: "importPick"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.verticalCenter: parent.verticalCenter
        text: "Pick photos"
        color: Skin.ink
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(16)
        font.weight: Font.DemiBold
        MouseArea {
            anchors.fill: parent
            anchors.margins: -8
            onClicked: Capture.importPhotos()
        }
    }
}
