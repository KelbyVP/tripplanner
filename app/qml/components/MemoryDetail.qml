pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories

Item {
    id: detail
    visible: Memories.selectedKind.length > 0

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
        MouseArea {
            anchors.fill: parent
            onClicked: Memories.clearSelection()
        }
    }

    Column {
        anchors.fill: parent
        anchors.margins: Theme.pageInset
        spacing: 8

        Text {
            width: parent.width
            text: Memories.selectedKind
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(16)
        }

        Text {
            width: parent.width
            text: Memories.durationLine
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            visible: Memories.durationLine.length > 0
        }

        Text {
            width: parent.width
            text: Memories.captionLabel
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
        }

        TextInput {
            objectName: "memoryCaption"
            width: parent.width
            text: Memories.selectedCaption
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(16)
            onEditingFinished: Memories.setSelectedCaption(text)
        }

        Text {
            text: Memories.keepLabel
            color: Skin.ink
            font.pixelSize: Theme.sp(14)
            MouseArea {
                anchors.fill: parent
                onClicked: Memories.clearSelection()
            }
        }

        Text {
            objectName: "memoryTrashAction"
            visible: Memories.trashLeaveLine.length === 0
            text: Memories.trashAction
            color: Skin.penRed
            font.pixelSize: Theme.sp(14)
            MouseArea {
                anchors.fill: parent
                onClicked: Memories.openConfirm()
            }
        }

        Text {
            visible: Memories.confirmOpen
            text: Memories.confirmLabel
            color: Skin.penRed
            font.pixelSize: Theme.sp(14)
            MouseArea {
                anchors.fill: parent
                onClicked: Memories.confirmTrashSelected()
            }
        }

        Text {
            objectName: "memoryRestore"
            visible: Memories.trashLeaveLine.length > 0
            text: Memories.restoreLabel
            color: Skin.ink
            font.pixelSize: Theme.sp(14)
            MouseArea {
                anchors.fill: parent
                onClicked: Memories.restoreSelected()
            }
        }

        Text {
            visible: Memories.trashLeaveLine.length > 0
            text: Memories.trashLeaveLine
            color: Skin.muted
            font.pixelSize: Theme.sp(12)
        }
    }
}
