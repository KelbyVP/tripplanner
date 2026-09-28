pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories

Item {
    id: tray
    objectName: "reviewTray"

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
        MouseArea {
            anchors.fill: parent
            onClicked: Memories.closeTray()
        }
    }

    // Finding 10: each row is the picture, a US weekday, and Back. No
    // confidence word, no reason line, no day chips, no use-for-next, no
    // share gate - every sentence this tray used to say beyond that is gone.
    ListView {
        id: list
        objectName: "reviewTrayList"
        anchors.fill: parent
        anchors.margins: Theme.pageInset
        clip: true
        model: Memories.tray
        boundsBehavior: Flickable.StopAtBounds
        spacing: 8

        delegate: Row {
            id: row
            required property string dayDate
            required property string source

            width: list.width
            height: Theme.diaryRowHeight
            spacing: 12

            Image {
                objectName: "reviewTrayPicture"
                anchors.verticalCenter: parent.verticalCenter
                width: parent.height
                height: parent.height
                fillMode: Image.PreserveAspectFit
                source: row.source
            }
            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: Memories.dayHeading(row.dayDate)
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
            }
            Text {
                objectName: "reviewTrayRowBack"
                anchors.verticalCenter: parent.verticalCenter
                text: Memories.backLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                font.weight: Font.DemiBold
                MouseArea {
                    anchors.fill: parent
                    onClicked: Memories.closeTray()
                }
            }
        }
    }
}
