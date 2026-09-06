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

    Text {
        id: back
        objectName: "captureBack"
        anchors.left: parent.left
        anchors.leftMargin: Theme.pageInset
        y: 8
        text: Capture.backLabel
        color: Skin.ink
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
        font.weight: Font.DemiBold
        MouseArea {
            anchors.fill: parent
            anchors.margins: -8
            onClicked: capture.backRequested()
        }
    }

    Text {
        objectName: "captureImport"
        anchors.right: parent.right
        anchors.rightMargin: Theme.pageInset
        y: 8
        text: "Import"
        color: Skin.ink
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
        font.weight: Font.DemiBold
        MouseArea {
            anchors.fill: parent
            anchors.margins: -8
            onClicked: Capture.openImport()
        }
    }

    // Before the first take this page was a blank field with a word in each
    // top corner and nothing between them, which reads as a screen that failed
    // to load. Every other list in the app answers empty with a sentence.
    Text {
        objectName: "captureEmpty"
        anchors.centerIn: parent
        width: parent.width - 48
        horizontalAlignment: Text.AlignHCenter
        visible: Capture.emptyLine.length > 0
        text: Capture.emptyLine
        color: Skin.muted
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
    }

    ListView {
        id: list
        objectName: "captureRecent"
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
            font.pixelSize: Theme.sp(14)
            leftPadding: Theme.pageInset
        }
    }

    ImportSheet {
        anchors.fill: parent
        visible: Capture.importOpen
        enabled: Capture.importOpen
    }
}
