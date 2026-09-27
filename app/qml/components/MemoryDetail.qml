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
            objectName: "memoryDetailBackdrop"
            anchors.fill: parent
            // Tapping beside the picture closes the detail. A tap on the
            // picture - and the release at the end of a pinch or drag - must
            // not: a gallery does not close itself when you let go of the
            // zoom.
            onClicked: function(mouse) {
                const p = mapToItem(memoryStillFrame, mouse.x, mouse.y)
                if (p.x >= 0 && p.x <= memoryStillFrame.width
                        && p.y >= 0 && p.y <= memoryStillFrame.height)
                    return
                Memories.clearSelection()
            }
        }
    }

    Column {
        anchors.fill: parent
        anchors.margins: Theme.pageInset
        spacing: 8

        Item {
            width: parent.width
            height: 28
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
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.verticalCenter: parent.verticalCenter
                text: Memories.selectedKind
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
            }
            Text {
                objectName: "memoryReset"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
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

        // Brief 18 K17 / TP-21 §5.4: paint poster or still via Image only —
        // never Qt Multimedia on the Memories path. Pinch scales the still
        // the way a phone gallery does.
        Item {
            id: memoryStillFrame
            objectName: "memoryStillFrame"
            width: parent.width
            height: Math.min(parent.width, 420)
            clip: true
            Image {
                id: memoryStill
                objectName: "memoryStill"
                // No anchors on the still: a DragHandler pans by writing x/y,
                // and an anchored item reasserts its anchor on every write,
                // which would make the pan a no-op (review B1). The still is
                // frame-sized, so at rest x=0/y=0 is the centered pose, and
                // onSourceChanged resets it there on every new selection.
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
                    // A two-finger pinch otherwise twists the photo. Zoom stays.
                    rotationAxis.enabled: false
                }
                DragHandler {
                    objectName: "memoryStillDrag"
                    target: memoryStill
                    xAxis.enabled: memoryStill.scale > 1.01
                    yAxis.enabled: memoryStill.scale > 1.01
                }
            }
        }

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
            wrapMode: TextInput.Wrap
            onEditingFinished: Memories.setSelectedCaption(text)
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
