pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner

// Overlay lists recent takes. The finder rectangle is paint-only until a
// camera source exists.
Item {
    id: page
    objectName: "captureScreen"

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    Rectangle {
        id: finder
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 220
        color: Skin.ink
    }

    ImportSheet {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: Theme.pageInset
        z: 1
    }

    Component.onCompleted: Capture.scanOnOpen()

    ListView {
        anchors.top: finder.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        clip: true
        model: Capture.recentModel

        delegate: Item {
            id: row
            required property string kind
            required property int index

            width: ListView.view.width
            height: 36
            Text {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.leftMargin: Theme.pageInset
                text: row.kind
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: 14
            }
        }
    }
}
