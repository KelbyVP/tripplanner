pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

// Overlay list of local takes. Not the Memories tab. No Multimedia.
Item {
    id: capture
    objectName: "captureScreen"
    signal backRequested()

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    Item {
        objectName: "captureBack"
        width: 48
        height: 36
        MouseArea {
            anchors.fill: parent
            onClicked: capture.backRequested()
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        anchors.topMargin: 36
        clip: true
        model: Capture.recentModel
        delegate: Text {
            required property string kind
            width: list.width
            height: 28
            text: kind
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: 14
            leftPadding: Theme.pageInset
        }
    }
}
