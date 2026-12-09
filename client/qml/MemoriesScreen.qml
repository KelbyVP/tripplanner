pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories

// Local captures. Take → stamp → list → open → filter → share.
// Capture writes go through the Capture singleton (Brief 15 host), never a
// second shutter stack under this screen.
Item {
    id: screen
    objectName: "memoriesScreen"
    readonly property bool showingEmpty: Memories.capturedCount === 0 && !Memories.trashOpen
    readonly property real columnWidth: Math.min(width, Theme.contentMaxWidth)
    readonly property real columnX: Math.round((width - columnWidth) / 2)

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    JournalGrain {
        anchors.fill: parent
    }

    Item {
        id: takeRow
        objectName: "memoriesTakeRow"
        x: screen.columnX + Theme.pageInset
        width: screen.columnWidth - (Theme.pageInset * 2)
        anchors.top: parent.top
        anchors.topMargin: 8
        height: 48
        readonly property real cellGap: 12
        readonly property real cellWidth: (width - 2 * cellGap) / 3
        visible: !Memories.trashOpen
        z: 2

        Rectangle {
            visible: Platform.hasCamera
            x: 0
            y: 0
            width: parent.cellWidth
            height: parent.height
            color: Skin.navy
            radius: 4
            Text {
                id: takePhotoText
                objectName: "memoriesTakePhoto"
                anchors.centerIn: parent
                text: Memories.takePhotoLabel
                color: Skin.kraft
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(18)
                font.weight: Font.DemiBold
            }
            MouseArea {
                objectName: "memoriesTakePhotoTap"
                anchors.fill: parent
                onClicked: {
                    Capture.mode = "photo"
                    Capture.openCamera()
                }
            }
        }
        Rectangle {
            visible: Platform.hasCamera
            x: parent.cellWidth + parent.cellGap
            y: 0
            width: parent.cellWidth
            height: parent.height
            color: Skin.navy
            radius: 4
            Text {
                id: takeVideoText
                objectName: "memoriesTakeVideo"
                anchors.centerIn: parent
                text: Memories.takeVideoLabel
                color: Skin.kraft
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(18)
                font.weight: Font.DemiBold
            }
            MouseArea {
                objectName: "memoriesTakeVideoTap"
                anchors.fill: parent
                onClicked: {
                    Capture.mode = "video"
                    Capture.openCamera()
                }
            }
        }
        Rectangle {
            id: talkCell
            readonly property bool live: Capture.state === "recording"
            x: 2 * (parent.cellWidth + parent.cellGap)
            y: 0
            width: parent.cellWidth
            height: parent.height
            color: talkCell.live ? Skin.talkLive : Skin.talkRest
            radius: 4
            Text {
                id: takeVoiceText
                objectName: "memoriesTakeVoice"
                anchors.centerIn: parent
                text: parent.live
                    ? Memories.stopLabel + " " + parent.formatElapsed(Capture.voiceElapsedS)
                    : Memories.takeVoiceLabel
                color: parent.live ? Skin.talkLiveText : Skin.talkRestText
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(18)
                font.weight: Font.DemiBold
            }
            function formatElapsed(s) {
                return Math.floor(s / 60) + ":" + (s % 60 < 10 ? "0" : "") + (s % 60)
            }
            MouseArea {
                objectName: "memoriesTakeVoiceTap"
                anchors.fill: parent
                onClicked: {
                    if (Capture.state === "recording")
                        Capture.stopVoice()
                    else
                        Capture.startVoice()
                }
            }
        }
    }

    Rectangle {
        id: addRow
        objectName: "memoriesAddRow"
        x: screen.columnX + Theme.pageInset
        width: screen.columnWidth - (Theme.pageInset * 2)
        anchors.top: takeRow.bottom
        anchors.topMargin: 8
        height: 44
        visible: !Memories.trashOpen
        color: "transparent"
        radius: 4
        border.color: Skin.navy
        border.width: 1
        Text {
            id: addEmptyText
            objectName: "memoriesEmptyAdd"
            anchors.centerIn: parent
            text: Memories.addPhotosLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(16)
            font.weight: Font.DemiBold
        }
        MouseArea {
            objectName: "memoriesEmptyAddTap"
            anchors.fill: parent
            onClicked: Capture.importPhotos()
        }
    }

    Item {
        id: filterRow
        objectName: "memoriesFilterRow"
        x: screen.columnX + Theme.pageInset
        width: screen.columnWidth - (Theme.pageInset * 2)
        anchors.top: addRow.bottom
        anchors.topMargin: 8
        height: 44
        readonly property real cellGap: 12
        readonly property real cellWidth: (width - 3 * cellGap) / 4
        visible: !Memories.trashOpen && Memories.capturedCount > 0
        z: 2

        Item {
            x: 0
            width: parent.cellWidth
            height: parent.height
            Rectangle {
                objectName: "memoriesFilterLibraryFill"
                anchors.fill: parent
                color: Skin.navy
                radius: 4
                visible: Memories.kindFilter.length === 0
            }
            Text {
                id: libraryText
                objectName: "memoriesFilterLibrary"
                anchors.centerIn: parent
                text: Memories.libraryLabel
                color: Memories.kindFilter.length === 0
                    ? Skin.memoriesFilterOnText : Skin.memoriesFilterOffText
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
            }
            MouseArea {
                anchors.fill: parent
                onClicked: Memories.setKindFilter("")
            }
        }
        Item {
            x: parent.cellWidth + parent.cellGap
            width: parent.cellWidth
            height: parent.height
            Rectangle {
                objectName: "memoriesFilterPhotoFill"
                anchors.fill: parent
                color: Skin.navy
                radius: 4
                visible: Memories.kindFilter === "photo"
            }
            Text {
                id: photoText
                objectName: "memoriesFilterPhoto"
                anchors.centerIn: parent
                text: Memories.photoLabel
                color: Memories.kindFilter === "photo"
                    ? Skin.memoriesFilterOnText : Skin.memoriesFilterOffText
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
            }
            MouseArea {
                anchors.fill: parent
                onClicked: Memories.setKindFilter("photo")
            }
        }
        Item {
            x: 2 * (parent.cellWidth + parent.cellGap)
            width: parent.cellWidth
            height: parent.height
            Rectangle {
                objectName: "memoriesFilterVideoFill"
                anchors.fill: parent
                color: Skin.navy
                radius: 4
                visible: Memories.kindFilter === "video"
            }
            Text {
                id: videoText
                objectName: "memoriesFilterVideo"
                anchors.centerIn: parent
                text: Memories.videoLabel
                color: Memories.kindFilter === "video"
                    ? Skin.memoriesFilterOnText : Skin.memoriesFilterOffText
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
            }
            MouseArea {
                anchors.fill: parent
                onClicked: Memories.setKindFilter("video")
            }
        }
        Item {
            x: 3 * (parent.cellWidth + parent.cellGap)
            width: parent.cellWidth
            height: parent.height
            Rectangle {
                objectName: "memoriesFilterVoiceFill"
                anchors.fill: parent
                color: Skin.navy
                radius: 4
                visible: Memories.kindFilter === "voice"
            }
            Text {
                id: voiceText
                objectName: "memoriesFilterVoice"
                anchors.centerIn: parent
                text: Memories.voiceLabel
                color: Memories.kindFilter === "voice"
                    ? Skin.memoriesFilterOnText : Skin.memoriesFilterOffText
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
            }
            MouseArea {
                anchors.fill: parent
                onClicked: Memories.setKindFilter("voice")
            }
        }
    }

    MemoriesPeopleRegion {
        x: screen.columnX + screen.columnWidth - Theme.pageInset - width
        anchors.top: filterRow.visible ? filterRow.bottom : parent.top
        anchors.topMargin: 8
        z: 1
    }

    Text {
        objectName: "memoriesFilterEmpty"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: filterRow.bottom
        anchors.topMargin: 36
        width: screen.columnWidth - 48
        horizontalAlignment: Text.AlignHCenter
        visible: Memories.filterEmptyLine.length > 0 && !Memories.trashOpen
        text: Memories.filterEmptyLine
        color: Skin.muted
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(16)
    }

    Column {
        x: screen.columnX + Theme.pageInset
        width: screen.columnWidth - (Theme.pageInset * 2)
        anchors.top: filterRow.visible ? filterRow.bottom
            : (addRow.visible ? addRow.bottom
            : (takeRow.visible ? takeRow.bottom : parent.top))
        anchors.topMargin: 8
        anchors.bottom: parent.bottom
        spacing: 8

        Item {
            objectName: "memoriesEmptyLine"
            width: parent.width
            height: Math.max(emptyText.implicitHeight,
                canLoader.active ? 44 : 0)
            visible: screen.showingEmpty

            Text {
                id: emptyText
                objectName: "memoriesEmpty"
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                text: Memories.emptyLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                horizontalAlignment: Text.AlignLeft
            }

            Loader {
                id: canLoader
                objectName: "memoriesEmptyCan"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: 44
                height: 44
                active: screen.showingEmpty && Memories.trashCount > 0
                    && Memories.capturedCount === 0
                sourceComponent: Canvas {
                    objectName: "memoriesCan"
                    width: 44
                    height: 44
                    onPaint: {
                        const ctx = getContext("2d")
                        ctx.clearRect(0, 0, width, height)
                        ctx.strokeStyle = Skin.binCanStroke
                        ctx.lineWidth = 2
                        ctx.lineCap = "round"
                        ctx.beginPath()
                        ctx.moveTo(10, 18)
                        ctx.lineTo(34, 18)
                        ctx.moveTo(18, 18)
                        ctx.lineTo(18, 14)
                        ctx.lineTo(26, 14)
                        ctx.lineTo(26, 18)
                        ctx.stroke()
                        ctx.beginPath()
                        ctx.moveTo(12, 21)
                        ctx.lineTo(15, 41)
                        ctx.lineTo(29, 41)
                        ctx.lineTo(32, 21)
                        ctx.closePath()
                        ctx.stroke()
                        ctx.beginPath()
                        ctx.moveTo(19, 26)
                        ctx.lineTo(19, 37)
                        ctx.moveTo(25, 26)
                        ctx.lineTo(25, 37)
                        ctx.stroke()
                    }
                    Component.onCompleted: requestPaint()
                    MouseArea {
                        objectName: "memoriesCanTap"
                        anchors.fill: parent
                        onClicked: Memories.openTrash()
                    }
                }
            }
        }

        Item {
            objectName: "memoriesTrashToggle"
            width: parent.width
            height: 48
            visible: Memories.trashOpen
            Text {
                objectName: "memoriesTrashBack"
                visible: Memories.trashOpen
                anchors.left: parent.left
                anchors.leftMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                text: Memories.backLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
                font.weight: Font.DemiBold
            }
            MouseArea {
                objectName: "memoriesTrashTap"
                anchors.fill: parent
                onClicked: Memories.closeTrash()
            }
        }

        Text {
            objectName: "memoriesPickerFallback"
            width: parent.width
            text: Memories.pickerFallbackLine
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            visible: Memories.pickerFallbackLine.length > 0
        }

        MemoriesListRegion {
            offerVisible: driveOffer.visible || voyageCard.visible
            offerHeight: driveOffer.height + (voyageCard.visible ? voyageCard.height + 8 : 0)
        }

        MemoriesDetailRegion {
        }

        VoyageStatsCard {
            id: voyageCard
            width: parent.width
        }

        Column {
            id: driveOffer
            objectName: "memoriesDriveOffer"
            width: parent.width
            spacing: 8
            visible: !Memories.trashOpen

            Text {
                objectName: "memoriesNoOffPhoneCopy"
                width: parent.width
                visible: !Memories.driveConnected
                    && Memories.noOffPhoneCopyLine.length > 0
                text: Memories.noOffPhoneCopyLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                horizontalAlignment: Text.AlignLeft
            }

            Text {
                objectName: "memoriesDriveSpace"
                width: parent.width
                visible: Memories.driveSpaceLine.length > 0
                text: Memories.driveSpaceLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                horizontalAlignment: Text.AlignLeft
            }

            Row {
                visible: !Memories.driveConnected
                objectName: "memoriesDriveActions"
                width: parent.width

                Rectangle {
                    width: parent.width
                    height: 48
                    color: Skin.navy
                    radius: 4
                    Text {
                        id: connectDriveText
                        objectName: "memoriesConnectDrive"
                        anchors.centerIn: parent
                        text: Memories.connectDriveLabel
                        color: Skin.kraft
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(18)
                        font.weight: Font.DemiBold
                    }
                    MouseArea {
                        objectName: "memoriesConnectDriveTap"
                        anchors.fill: parent
                        onClicked: Memories.connectDrive()
                    }
                }
            }

            Text {
                objectName: "memoriesNotNow"
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                visible: !Memories.driveConnected
                text: Memories.notNowLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
                font.weight: Font.DemiBold
                MouseArea {
                    objectName: "memoriesNotNowTap"
                    anchors.fill: parent
                    onClicked: Memories.notNow()
                }
            }
        }
    }

    Text {
        objectName: "memoriesCaptureToast"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 24
        z: 5
        visible: Capture.toast.length > 0
        text: Capture.toast
        color: Skin.ink
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
        font.weight: Font.DemiBold
    }
}
