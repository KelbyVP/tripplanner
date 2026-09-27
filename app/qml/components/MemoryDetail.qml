pragma ComponentBehavior: Bound
import QtQuick
import QtMultimedia
import TripPlanner.Skin
import TripPlanner.Memories

Item {
    id: detail
    visible: Memories.selectedKind.length > 0
    // Step 5: the system back key does the same as the on-screen Back, so the
    // detail takes focus and watches for it.
    focus: true

    Keys.onPressed: (event) => {
        if (event.key === Qt.Key_Back) {
            event.accepted = true
            Memories.clearSelection()
        }
    }

    // Full-screen dark backdrop. The photo is never a strip inside bands: the
    // still fills every edge and the when/where/label float on it.
    Rectangle {
        anchors.fill: parent
        color: Skin.ink
        z: 0
    }

    // Step 5: catch every tap so nothing under the page runs, and do not
    // dismiss on a tap. This swallows any tap the controls do not handle first.
    MouseArea {
        objectName: "memoryTapCatcher"
        anchors.fill: parent
        z: 0
        onClicked: { /* swallow - the open picture does not dismiss on a tap */ }
    }

    // The photo uses the whole screen. No anchors on the still itself: a pan
    // writes x/y, and an anchor would put it back. When/where/label float on a
    // scrim above it, so the frame stays full screen.
    Item {
        id: memoryStillFrame
        objectName: "memoryStillFrame"
        property real dragX: 0
        property int slideStep: 0
        function slideTo(target) {
            slideAnim.to = target
            slideAnim.start()
        }
        anchors.fill: parent
        clip: true
        z: 1
        NumberAnimation {
            id: slideAnim
            target: memoryStillFrame
            property: "dragX"
            duration: 180
            easing.type: Easing.OutCubic
            onFinished: {
                if (memoryStillFrame.slideStep === 0)
                    return
                const step = memoryStillFrame.slideStep
                memoryStillFrame.slideStep = 0
                if (!Memories.selectNeighbor(step))
                    memoryStillFrame.slideTo(0)
                else
                    memoryStillFrame.dragX = 0
            }
        }
        Item {
            x: memoryStillFrame.dragX
            width: parent.width
            height: parent.height
        Image {
            id: incomingStill
            width: parent.parent.width
            height: parent.parent.height
            x: memoryStillFrame.dragX < 0 || memoryStillFrame.slideStep > 0
               ? parent.parent.width : -parent.parent.width
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            visible: source.toString().length > 0
            source: Memories.neighborSource(memoryStillFrame.dragX < 0 || memoryStillFrame.slideStep > 0 ? 1 : -1)
        }
        Image {
            id: memoryStill
            objectName: "memoryStill"
            width: parent.width
            height: parent.height
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            // The photo widget shows a photo's file, or a video's poster. A
            // voice row has no still: its transcript lives in the meta column.
            visible: Memories.selectedKind !== Memories.voiceLabel
                && source.toString().length > 0
            source: {
                if (Memories.selectedKind === Memories.photoLabel) {
                    if (Memories.selectedPoster.length > 0)
                        return Memories.selectedPoster
                    return Memories.selectedSource
                }
                return Memories.selectedPoster
            }
            onSourceChanged: {
                scale = 1
                rotation = 0
                x = 0
                y = 0
            }
            // Step 5: when the pinch returns to normal size, center the picture
            // again (a leftover pan would leave it off-center) and Reset hides
            // via its own scale binding.
            onScaleChanged: {
                if (scale <= 1.01) {
                    x = 0
                    y = 0
                }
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
            enabled: Memories.selectedKind === Memories.photoLabel
            xAxis.enabled: memoryStill.scale <= 1.01
            yAxis.enabled: false
            onTranslationChanged: {
                if (memoryStill.scale <= 1.01)
                    memoryStillFrame.dragX = activeTranslation.x
            }
            onActiveChanged: {
                if (active || memoryStill.scale > 1.01)
                    return
                const dx = memoryStillFrame.dragX
                if (Math.abs(dx) < memoryStillFrame.width * 0.18) {
                    memoryStillFrame.slideStep = 0
                    memoryStillFrame.slideTo(0)
                    return
                }
                memoryStillFrame.slideStep = dx < 0 ? 1 : -1
                memoryStillFrame.slideTo(dx < 0 ? -memoryStillFrame.width : memoryStillFrame.width)
            }
        }
        }

        // Video plays in its own surface, never inside the photo widget. The
        // poster (photo) still is the only thing the photo widget shows for a
        // video; this surface appears once the traveler asks to play.
        Item {
            id: detailVideoHost
            objectName: "detailVideoHost"
            visible: Memories.selectedKind === Memories.videoLabel
            anchors.fill: parent
            property bool detailPlaying: false
            Video {
                id: detailVideo
                objectName: "detailVideo"
                anchors.fill: parent
                fillMode: VideoOutput.PreserveAspectFit
                source: Memories.selectedSource
                onStopped: if (detailVideoHost.detailPlaying) detailVideoHost.detailPlaying = false
            }
            Canvas {
                objectName: "detailPlayMark"
                visible: !detailVideoHost.detailPlaying
                anchors.centerIn: parent
                width: 64
                height: 64
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)
                    ctx.fillStyle = "rgba(0,0,0,0.55)"
                    ctx.beginPath()
                    ctx.arc(width / 2, height / 2, 32, 0, 2 * Math.PI)
                    ctx.fill()
                    ctx.fillStyle = "white"
                    ctx.beginPath()
                    ctx.moveTo(25, 16)
                    ctx.lineTo(48, 32)
                    ctx.lineTo(25, 48)
                    ctx.closePath()
                    ctx.fill()
                }
                Component.onCompleted: requestPaint()
            }
            MouseArea {
                objectName: "detailVideoTap"
                anchors.fill: parent
                onClicked: {
                    if (detailVideoHost.detailPlaying) { detailVideo.stop(); detailVideoHost.detailPlaying = false }
                    else { detailVideo.play(); detailVideoHost.detailPlaying = true }
                }
            }
        }
    }

    // Top bar floats over the photo on a scrim. Back on the left, Reset on the
    // right (Reset only while zoomed). A translucent strip keeps them readable
    // without a band that shrinks the photo.
    Item {
        id: topBar
        anchors.fill: parent
        z: 3
        Rectangle {
            anchors.fill: parent
            color: Skin.ink
            opacity: 0.42
            visible: true
        }
        Text {
            id: back
            objectName: "memoryBack"
            anchors.left: parent.left
            anchors.leftMargin: Theme.pageInset
            anchors.top: parent.top
            anchors.topMargin: Theme.pageInset
            text: Memories.backLabel
            color: Skin.kraft
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(18)
            font.weight: Font.DemiBold
            MouseArea {
                objectName: "memoryBackTap"
                anchors.fill: parent
                anchors.margins: -16
                onClicked: Memories.clearSelection()
            }
        }
        Text {
            objectName: "memoryReset"
            anchors.right: parent.right
            anchors.rightMargin: Theme.pageInset
            anchors.top: parent.top
            anchors.topMargin: Theme.pageInset
            visible: memoryStill.scale > 1.01
            text: Memories.resetLabel
            color: Skin.kraft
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

    // When, where, the label, next/previous and the actions float at the
    // bottom on a scrim. Not a band: the photo stays full screen behind it.
    // The wrapper is an Item so a scrim Rectangle can fill it; the content is a
    // Column that sizes the wrapper.
    Item {
        id: meta
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Theme.pageInset
        height: metaColumn.height
        z: 3

        Rectangle {
            id: metaScrim
            anchors.fill: parent
            color: Skin.ink
            opacity: 0.42
        }

        Column {
            id: metaColumn
            width: parent.width
            spacing: 6

        Text {
            width: parent.width
            text: Memories.selectedWhen
            color: Skin.kraft
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            visible: Memories.selectedWhen.length > 0
        }

        Text {
            width: parent.width
            text: Memories.selectedWhere
            color: Skin.kraft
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

        Text {
            objectName: "memoryTranscript"
            width: parent.width
            text: Memories.selectedTranscript
            color: Skin.kraft
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            wrapMode: Text.Wrap
            visible: Memories.selectedKind === Memories.voiceLabel
                && Memories.selectedTranscript.length > 0
        }

        Item {
            id: captionRow
            objectName: "memoryCaptionRow"
            width: parent.width
            Text {
                anchors.fill: parent
                visible: captionField.text.length === 0
                text: Memories.captionLabel
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
                verticalAlignment: Text.AlignVCenter
            }
            // Step 5: the field grows with its content (auto height) instead of
            // a one-line band, and Done dismisses the keyboard leaving the
            // picture up. It never rebuilds the page per letter (the C++ keeps
            // the list model untouched while typing).
            TextInput {
                id: captionField
                objectName: "memoryCaption"
                anchors.left: parent.left
                anchors.right: captionDone.left
                anchors.rightMargin: 12
                height: Math.max(Theme.sp(28), implicitHeight)
                text: Memories.selectedCaption
                color: Skin.kraft
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
                verticalAlignment: TextInput.AlignVCenter
                wrapMode: TextInput.Wrap
                onTextEdited: Memories.setSelectedCaption(text)
            }
            Text {
                id: captionDone
                objectName: "memoryCaptionDone"
                anchors.right: parent.right
                anchors.verticalCenter: captionField.verticalCenter
                text: Memories.doneLabel
                color: Skin.kraft
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
                font.weight: Font.DemiBold
                MouseArea {
                    objectName: "memoryCaptionDoneTap"
                    anchors.fill: parent
                    anchors.margins: -8
                    onClicked: {
                        captionField.focus = false
                    }
                }
            }
        }

        Row {
            spacing: 16
            Text {
                objectName: "memoryPrevious"
                text: Memories.previousLabel
                color: Skin.kraft
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
                font.weight: Font.DemiBold
                MouseArea {
                    objectName: "memoryPreviousTap"
                    anchors.fill: parent
                    anchors.margins: -8
                    onClicked: Memories.selectNeighbor(-1)
                }
            }
            Text {
                objectName: "memoryNext"
                text: Memories.nextLabel
                color: Skin.kraft
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
                font.weight: Font.DemiBold
                MouseArea {
                    objectName: "memoryNextTap"
                    anchors.fill: parent
                    anchors.margins: -8
                    onClicked: Memories.selectNeighbor(1)
                }
            }
        }

        Row {
            spacing: 12
            Item {
                objectName: "memoryTrashAction"
                visible: Memories.trashLeaveLine.length === 0
                width: 48
                height: 48
                Canvas {
                    anchors.fill: parent
                    onPaint: {
                        const ctx = getContext("2d")
                        ctx.clearRect(0, 0, width, height)
                        ctx.strokeStyle = Skin.penRed
                        ctx.lineWidth = 2
                        ctx.lineCap = "round"
                        ctx.beginPath()
                        ctx.moveTo(14, 16)
                        ctx.lineTo(34, 16)
                        ctx.moveTo(20, 16)
                        ctx.lineTo(20, 13)
                        ctx.lineTo(28, 13)
                        ctx.lineTo(28, 16)
                        ctx.stroke()
                        ctx.beginPath()
                        ctx.moveTo(16, 18)
                        ctx.lineTo(18, 38)
                        ctx.lineTo(30, 38)
                        ctx.lineTo(32, 18)
                        ctx.closePath()
                        ctx.stroke()
                        ctx.beginPath()
                        ctx.moveTo(22, 22)
                        ctx.lineTo(22, 34)
                        ctx.moveTo(26, 22)
                        ctx.lineTo(26, 34)
                        ctx.stroke()
                    }
                    Component.onCompleted: requestPaint()
                }
                MouseArea {
                    objectName: "memoryTrashTap"
                    anchors.fill: parent
                    // Confirm is the second step. Tapping the can again dismisses
                    // it — that dismiss is neither Back nor a delete.
                    onClicked: Memories.confirmOpen ? Memories.closeConfirm() : Memories.openConfirm()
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
                color: Skin.kraft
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
}
