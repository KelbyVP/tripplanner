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
    }

    Item {
        id: topBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: Theme.pageInset
        height: 36
        z: 2
        Text {
            id: back
            objectName: "memoryBack"
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: Memories.backLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(16)
            font.weight: Font.DemiBold
            MouseArea {
                objectName: "memoryBackTap"
                anchors.fill: parent
                anchors.margins: -8
                onClicked: Memories.clearSelection()
            }
        }
        Text {
            objectName: "memoryReset"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            visible: memoryStill.scale > 1.01
            text: Memories.resetLabel
            color: Skin.navy
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(16)
            font.weight: Font.DemiBold
            MouseArea {
                objectName: "memoryResetTap"
                anchors.fill: parent
                anchors.margins: -8
                onClicked: {
                    memoryStill.scale = 1
                    memoryStill.rotation = 0
                    memoryStill.x = 0
                    memoryStill.y = 0
                }
            }
        }
    }

    // The photo uses the screen between Back and the time. No anchors on the
    // still itself: a pan writes x/y, and an anchor would put it back.
    Item {
        id: memoryStillFrame
        objectName: "memoryStillFrame"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: topBar.bottom
        anchors.bottom: meta.top
        clip: true
        z: 1
        Image {
            id: memoryStill
            objectName: "memoryStill"
            width: parent.width
            height: parent.height
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            visible: source.toString().length > 0
            source: {
                if (Memories.selectedPoster.length > 0)
                    return Memories.selectedPoster
                return Memories.selectedSource
            }
            onSourceChanged: {
                scale = 1
                rotation = 0
                x = 0
                y = 0
            }
            PinchHandler {
                objectName: "memoryStillPinch"
                target: memoryStill
                minimumScale: 1
                maximumScale: 5
                rotationAxis.enabled: false
            }
            DragHandler {
                objectName: "memoryStillDrag"
                target: memoryStill
                xAxis.enabled: memoryStill.scale > 1.01
                yAxis.enabled: memoryStill.scale > 1.01
            }
        }
        DragHandler {
            objectName: "memorySwipe"
            target: null
            xAxis.enabled: memoryStill.scale <= 1.01
            yAxis.enabled: false
            onActiveChanged: {
                if (active)
                    return
                const dx = centroid.position.x - centroid.pressPosition.x
                if (Math.abs(dx) < 48)
                    return
                Memories.selectNeighbor(dx < 0 ? 1 : -1)
            }
        }
    }

    Column {
        id: meta
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Theme.pageInset
        spacing: 6
        z: 2

        Text {
            width: parent.width
            text: Memories.selectedWhen
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            visible: Memories.selectedWhen.length > 0
        }

        Text {
            width: parent.width
            text: Memories.selectedWhere
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            visible: Memories.selectedWhere.length > 0
        }

        Text {
            width: parent.width
            text: Memories.durationLine
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            visible: Memories.durationLine.length > 0
                && Memories.selectedKind !== Memories.photoLabel
        }

        Item {
            width: parent.width
            height: Theme.sp(28)
            Text {
                anchors.fill: parent
                visible: captionField.text.length === 0
                text: Memories.captionLabel
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
                verticalAlignment: Text.AlignVCenter
            }
            TextInput {
                id: captionField
                objectName: "memoryCaption"
                anchors.fill: parent
                text: Memories.selectedCaption
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
                verticalAlignment: TextInput.AlignVCenter
                onTextEdited: Memories.setSelectedCaption(text)
            }
        }

        Row {
            spacing: 12
            Item {
                objectName: "memoryTrashAction"
                visible: Memories.trashLeaveLine.length === 0
                width: 28
                height: 28
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.bottom: parent.bottom
                    width: 16
                    height: 16
                    color: "transparent"
                    border.color: Skin.penRed
                    border.width: 2
                }
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    anchors.top: parent.top
                    anchors.topMargin: 4
                    width: 20
                    height: 2
                    color: Skin.penRed
                }
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -8
                    onClicked: Memories.openConfirm()
                }
            }
            Text {
                visible: Memories.confirmOpen
                text: Memories.confirmLabel
                color: Skin.penRed
                font.family: Skin.fontSans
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
                font.family: Skin.fontSans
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
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
            }
        }
    }
}
