pragma ComponentBehavior: Bound
import QtQuick
import QtMultimedia
import TripPlanner.Skin
import TripPlanner.Memories

// Local captures. Take → stamp → list → open → filter → share.
// Capture writes go through the Capture singleton (Brief 15 host), never a
// second shutter stack under this screen.
Item {
    id: screen
    objectName: "memoriesScreen"
    readonly property bool showingEmpty: Memories.capturedCount === 0 && !Memories.trashOpen

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    JournalGrain {
        anchors.fill: parent
    }

    // Primary take actions — clear words, not an icon-only bar under Enroll.
    // Step 2: a Flow (not a Row) so the three full-size verbs wrap instead of
    // being squeezed; Talk stays on screen at full size on a narrow phone.
    Flow {
        id: takeRow
        objectName: "memoriesTakeRow"
        width: parent.width - (Theme.pageInset * 2)
        anchors.left: parent.left
        anchors.leftMargin: Theme.pageInset
        anchors.top: parent.top
        anchors.topMargin: 8
        spacing: 16
        visible: !Memories.trashOpen
        z: 2

        Rectangle {
            visible: Platform.hasCamera
            implicitWidth: Math.max(takePhotoText.implicitWidth + 28, 48)
            implicitHeight: 48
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
                    // Step 3: the verb means "take a picture", so it forces
                    // photo mode before the camera opens.
                    Capture.mode = "photo"
                    Capture.openCamera()
                }
            }
        }
        Rectangle {
            visible: Platform.hasCamera
            implicitWidth: Math.max(takeVideoText.implicitWidth + 28, 48)
            implicitHeight: 48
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
            visible: !Memories.trashOpen
            implicitWidth: Math.max(addEmptyText.implicitWidth + 28, 48)
            implicitHeight: 48
            color: Skin.navy
            radius: 4
            border.color: Skin.kraft
            border.width: 1
            Text {
                id: addEmptyText
                objectName: "memoriesEmptyAdd"
                anchors.centerIn: parent
                text: Memories.addPhotosLabel
                color: Skin.kraft
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(18)
                font.weight: Font.DemiBold
            }
            MouseArea {
                objectName: "memoriesEmptyAddTap"
                anchors.fill: parent
                // Step 4: the system picker, never the in-app import sheet.
                onClicked: Capture.importPhotos()
            }
        }
        Rectangle {
            readonly property bool live: Capture.state === "recording"
            implicitWidth: Math.max(takeVoiceText.implicitWidth + 28, 48)
            implicitHeight: 48
            color: Skin.navy
            radius: 4
            Text {
                id: takeVoiceText
                objectName: "memoriesTakeVoice"
                anchors.centerIn: parent
                // Step 2: Talk becomes a visible Stop control with a timer
                // while a take records. "Stop" is a bind, never a literal; the
                // M:SS count is live content, not chrome.
                text: parent.live
                    ? Memories.stopLabel + " " + parent.formatElapsed(Capture.voiceElapsedS)
                    : Memories.takeVoiceLabel
                color: Skin.kraft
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

    // Step 4: one bind says the pictures live only in this app. It sits under
    // the filter row so it does not paint on top of Library / Photo / Video / Voice.
    Text {
        id: localOnlyLine
        objectName: "memoriesLocalOnly"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: Theme.pageInset
        anchors.rightMargin: Theme.pageInset
        anchors.top: filterRow.visible ? filterRow.bottom : takeRow.bottom
        anchors.topMargin: 8
        visible: !Memories.trashOpen && Memories.capturedCount > 0
        text: Memories.localOnlyLine
        color: Skin.muted
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
        horizontalAlignment: Text.AlignLeft
        z: 2
    }

    // Step 2: park "Nothing captured." directly under the take buttons, full
    // width, instead of floating it centered at a fixed offset.
    Text {
        objectName: "memoriesEmpty"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: Theme.pageInset
        anchors.rightMargin: Theme.pageInset
        anchors.top: takeRow.bottom
        anchors.topMargin: 12
        visible: screen.showingEmpty
        text: Memories.emptyLine
        color: Skin.muted
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
        horizontalAlignment: Text.AlignLeft
    }

    // Kind filter on the same page (Brief 18 K26 / TP-21 §5.5).
    Row {
        id: filterRow
        objectName: "memoriesFilterRow"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: takeRow.visible ? takeRow.bottom : parent.top
        anchors.leftMargin: Theme.pageInset
        anchors.rightMargin: Theme.pageInset
        anchors.topMargin: takeRow.visible ? 10 : 8
        spacing: 12
        visible: !Memories.trashOpen && Memories.capturedCount > 0
        z: 2

        Item {
            implicitWidth: libraryText.implicitWidth + 8
            implicitHeight: libraryText.implicitHeight + 8
            Text {
                id: libraryText
                objectName: "memoriesFilterLibrary"
                text: Memories.libraryLabel
                color: Skin.ink
                opacity: Memories.kindFilter.length === 0 ? 1 : 0.45
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(18)
            }
            Rectangle {
                objectName: "memoriesFilterLibraryMark"
                anchors.left: libraryText.left
                anchors.right: libraryText.right
                anchors.top: libraryText.bottom
                anchors.topMargin: 2
                height: 3
                radius: 1
                color: Skin.navy
                visible: Memories.kindFilter.length === 0
            }
            MouseArea {
                anchors.fill: parent
                onClicked: Memories.setKindFilter("")
            }
        }
        Item {
            implicitWidth: photoText.implicitWidth + 8
            implicitHeight: photoText.implicitHeight + 8
            Text {
                id: photoText
                objectName: "memoriesFilterPhoto"
                text: Memories.photoLabel
                color: Skin.ink
                opacity: Memories.kindFilter === "photo" ? 1 : 0.45
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(18)
            }
            Rectangle {
                objectName: "memoriesFilterPhotoMark"
                anchors.left: photoText.left
                anchors.right: photoText.right
                anchors.top: photoText.bottom
                anchors.topMargin: 2
                height: 3
                radius: 1
                color: Skin.navy
                visible: Memories.kindFilter === "photo"
            }
            MouseArea {
                anchors.fill: parent
                onClicked: Memories.setKindFilter("photo")
            }
        }
        Item {
            implicitWidth: videoText.implicitWidth + 8
            implicitHeight: videoText.implicitHeight + 8
            Text {
                id: videoText
                objectName: "memoriesFilterVideo"
                text: Memories.videoLabel
                color: Skin.ink
                opacity: Memories.kindFilter === "video" ? 1 : 0.45
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(18)
            }
            Rectangle {
                objectName: "memoriesFilterVideoMark"
                anchors.left: videoText.left
                anchors.right: videoText.right
                anchors.top: videoText.bottom
                anchors.topMargin: 2
                height: 3
                radius: 1
                color: Skin.navy
                visible: Memories.kindFilter === "video"
            }
            MouseArea {
                anchors.fill: parent
                onClicked: Memories.setKindFilter("video")
            }
        }
        Item {
            implicitWidth: voiceText.implicitWidth + 8
            implicitHeight: voiceText.implicitHeight + 8
            Text {
                id: voiceText
                objectName: "memoriesFilterVoice"
                text: Memories.voiceLabel
                color: Skin.ink
                opacity: Memories.kindFilter === "voice" ? 1 : 0.45
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(18)
            }
            Rectangle {
                objectName: "memoriesFilterVoiceMark"
                anchors.left: voiceText.left
                anchors.right: voiceText.right
                anchors.top: voiceText.bottom
                anchors.topMargin: 2
                height: 3
                radius: 1
                color: Skin.navy
                visible: Memories.kindFilter === "voice"
            }
            MouseArea {
                anchors.fill: parent
                onClicked: Memories.setKindFilter("voice")
            }
        }
    }

    // Enroll is person search — secondary, never the empty-state hero.
    Text {
        objectName: "memoriesEnroll"
        anchors.right: parent.right
        anchors.rightMargin: Theme.pageInset
        anchors.top: filterRow.visible ? filterRow.bottom : parent.top
        anchors.topMargin: filterRow.visible ? 8 : 8
        z: 1
        visible: false
        text: Memories.enrollLabel
        color: Skin.ink
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
        MouseArea {
            objectName: "memoriesEnrollTap"
            anchors.fill: parent
            anchors.margins: -8
            onClicked: Memories.openSearch()
        }
    }

    Text {
        objectName: "memoriesFilterEmpty"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: filterRow.bottom
        anchors.topMargin: 36
        width: parent.width - 48
        horizontalAlignment: Text.AlignHCenter
        visible: Memories.filterEmptyLine.length > 0 && !Memories.trashOpen
        text: Memories.filterEmptyLine
        color: Skin.muted
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(16)
    }

    Column {
        anchors.fill: parent
        anchors.leftMargin: Theme.pageInset
        anchors.rightMargin: Theme.pageInset
        anchors.topMargin: (takeRow.visible ? takeRow.height + 10 : 0)
            + (filterRow.visible ? filterRow.height + 8 : 0)
            + (localOnlyLine.visible ? localOnlyLine.height + 8 : 0)
        visible: Memories.hasItems || Memories.trashOpen || Memories.trashLabel.length > 0
        spacing: 8

        // The library toggle is the can, not the word Trash (finding 8). While
        // the bin is open the same control says Back via the existing backLabel
        // bind, so the traveler is never stranded on the bin.
        Item {
            objectName: "memoriesTrashToggle"
            width: parent.width
            height: 48
            visible: Memories.trashOpen || Memories.trashLabel.length > 0
            Canvas {
                objectName: "memoriesCan"
                visible: !Memories.trashOpen
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                width: 44
                height: 44
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)
                    ctx.strokeStyle = Skin.penRed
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
            }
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
                onClicked: Memories.trashOpen ? Memories.closeTrash() : Memories.openTrash()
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

        Flickable {
            id: library
            objectName: "memoriesList"
            property var model: Memories.items
            visible: !Memories.trashOpen
            width: parent.width
            height: parent.height - y
            contentWidth: width
            contentHeight: grid.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Flow {
                id: grid
                objectName: "memoriesGrid"
                width: library.width
                spacing: 4

                Repeater {
                    model: Memories.items
                    delegate: Item {
                        id: row
                        required property string id
                        required property string kind
                        required property string kindLabel
                        required property string poster
                        required property string fileUrl
                        required property string transcript
                        required property string dayDate
                        required property bool isHeader

                        readonly property int tile: Math.floor((grid.width - 8) / 3)
                        property bool playing: false
                        width: row.isHeader ? grid.width : row.tile
                        height: row.isHeader ? 64 : row.tile

                Text {
                    id: dayHeader
                    objectName: "memoriesDayTitle"
                    visible: row.isHeader
                    text: Memories.dayHeading(row.dayDate)
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    // Real tap target (finding 16): the day title opens the day's
                    // first picture instead of reading as decoration.
                    MouseArea {
                        objectName: "memoriesDayTitleTap"
                        anchors.fill: parent
                        anchors.margins: -4
                        onClicked: Memories.openDay(row.dayDate)
                    }
                }


                // Share on the day header (fail-closed via shareDayEnabled).
                Text {
                    objectName: "memoriesShareDay"
                    visible: row.isHeader && !Memories.trashOpen && Memories.shareDayEnabled
                    anchors.right: parent.right
                    anchors.top: parent.top
                    text: Memories.shareDayLabel
                    color: Skin.ink
                    opacity: Memories.shareDayEnabled ? 1 : 0.4
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    MouseArea {
                        objectName: "memoriesShareDayTap"
                        anchors.fill: parent
                        anchors.margins: -4
                        onClicked: Memories.shareDay(row.dayDate)
                    }
                }

                Image {
                    id: thumb
                    objectName: "memoriesRowThumb"
                    visible: !row.isHeader && row.poster.length > 0
                    anchors.fill: parent
                    anchors.margins: 2
                    source: row.poster
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                }

                MediaPlayer {
                    id: tileVoice
                    objectName: "memoriesRowVoice"
                    source: row.fileUrl
                }

                // Voice tiles have no poster; show the stored transcript.
                Text {
                    visible: !row.isHeader && row.kind === "voice"
                    anchors.centerIn: parent
                    width: parent.width - 8
                    height: parent.height - 8
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    text: row.transcript.length > 0 ? row.transcript : row.kindLabel
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    wrapMode: Text.Wrap
                    elide: Text.ElideRight
                }

                Rectangle {
                    visible: !row.isHeader
                    anchors.fill: parent
                    anchors.margins: 2
                    color: "transparent"
                    border.color: Skin.navy
                    border.width: 1
                }

                Text {
                    visible: !row.isHeader && row.poster.length === 0 && row.kind !== "voice"
                    anchors.centerIn: parent
                    width: parent.width - 8
                    horizontalAlignment: Text.AlignHCenter
                    text: row.kindLabel
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    elide: Text.ElideRight
                }

                // Play mark on a video tile (finding 16). A triangle over the
                // poster; the tap opens the detail, where the clip plays.
                Canvas {
                    id: tilePlayMark
                    objectName: "memoriesRowPlayMark"
                    visible: !row.isHeader && row.kind === "video"
                    anchors.centerIn: parent
                    width: 36
                    height: 36
                    onPaint: {
                        const ctx = getContext("2d")
                        ctx.clearRect(0, 0, width, height)
                        ctx.fillStyle = "rgba(0,0,0,0.55)"
                        ctx.beginPath()
                        ctx.arc(width / 2, height / 2, 18, 0, 2 * Math.PI)
                        ctx.fill()
                        ctx.fillStyle = "white"
                        ctx.beginPath()
                        ctx.moveTo(14, 10)
                        ctx.lineTo(27, 18)
                        ctx.lineTo(14, 26)
                        ctx.closePath()
                        ctx.fill()
                    }
                    Component.onCompleted: requestPaint()
                }

                MouseArea {
                    objectName: "memoriesThumbTap"
                    anchors.fill: parent
                    enabled: !row.isHeader
                    onClicked: {
                        if (row.kind === "video") {
                            Memories.select(row.id)
                        } else if (row.kind === "voice") {
                            if (row.playing) { tileVoice.stop(); row.playing = false }
                            else { tileVoice.play(); row.playing = true }
                        } else {
                            Memories.select(row.id)
                        }
                    }
                }
                    }
                }
            }
        }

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
    }

    // Product-spec 14.6. The Drive backup offer, parked at the foot of the
    // page so it never paints over the take verbs or the filter row. Two
    // controls and two honest lines, every word a ViewModel bind - not one
    // QML literal. Not now stores the decline and the same two controls
    // remain; the space line informs and never blocks a take.
    Column {
        id: driveOffer
        objectName: "memoriesDriveOffer"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.pageInset
        anchors.rightMargin: Theme.pageInset
        anchors.bottomMargin: 12
        spacing: 8
        visible: !Memories.trashOpen
        z: 2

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
            // A saved account retires both controls. Not now leaves them up.
            visible: !Memories.driveConnected
            objectName: "memoriesDriveActions"
            spacing: 16

            Rectangle {
                implicitWidth: Math.max(connectDriveText.implicitWidth + 28, 48)
                implicitHeight: 48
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
            Rectangle {
                implicitWidth: Math.max(notNowText.implicitWidth + 28, 48)
                implicitHeight: 48
                color: Skin.navy
                radius: 4
                border.color: Skin.kraft
                border.width: 1
                Text {
                    id: notNowText
                    objectName: "memoriesNotNow"
                    anchors.centerIn: parent
                    text: Memories.notNowLabel
                    color: Skin.kraft
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(18)
                    font.weight: Font.DemiBold
                }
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
