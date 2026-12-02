pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories

ListView {
    id: trashList
    objectName: "memoriesTrashList"
    visible: Memories.trashOpen
    width: parent.width
    height: parent.height - y
    clip: true
    model: Memories.trashItems
    boundsBehavior: Flickable.StopAtBounds
    delegate: Item {
        id: trashRow
        required property string id
        required property string kindLabel
        required property string poster
        required property string trashLeaveLine
        width: trashList.width
        height: 64
        Image {
            visible: trashRow.poster.length > 0
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            width: 48
            height: 48
            source: trashRow.poster
            fillMode: Image.PreserveAspectCrop
        }
        Text {
            anchors.left: parent.left
            anchors.leftMargin: trashRow.poster.length > 0 ? 60 : 0
            anchors.right: restoreTrash.left
            anchors.verticalCenter: parent.verticalCenter
            text: trashRow.trashLeaveLine.length > 0 ? trashRow.trashLeaveLine : trashRow.kindLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            elide: Text.ElideRight
        }
        Text {
            id: restoreTrash
            objectName: "memoriesRestore"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: Memories.restoreLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            MouseArea {
                objectName: "memoriesRestoreTap"
                anchors.fill: parent
                onClicked: {
                    Memories.select(trashRow.id)
                    Memories.restoreSelected()
                }
            }
        }
    }
}
