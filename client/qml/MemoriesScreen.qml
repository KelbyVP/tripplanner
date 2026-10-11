pragma ComponentBehavior: Bound
import QtQuick
import QtMultimedia
import TripPlanner.Skin
import TripPlanner.Memories

// Local captures. Take → stamp → list → open → filter → share.
// Capture writes go through the Capture singleton (Brief 15 host), never a
// second shutter stack under this screen.
//
// memories-layout-1002: the take row is one line of three equal-width cells,
// Add photos is its own full-width row under them, the kind filters are four
// equal columns on their own line, the day headers are one 32px line with the
// can at the end of the first one, and the Drive offer sits in the layout
// under the photos instead of anchored over them. The cells carry explicit
// bindings rather than a positioner, so the geometry holds on an import-only
// machine where the camera cells are invisible but still positioned.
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
    // One line of three equal cells: Take photo, Take video, Talk. The cells
    // are never sized to their text and Talk never wraps onto a second line.
    Item {
        id: takeRow
        objectName: "memoriesTakeRow"
        width: parent.width - (Theme.pageInset * 2)
        anchors.left: parent.left
        anchors.leftMargin: Theme.pageInset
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
                    // The verb means "take a picture", so it forces photo
                    // mode before the camera opens.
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
            // Live, the cell is the colour-blind-safe amber stop control with
            // the page ink on it; at rest it wears the navy pill with kraft
            // text. Both states are palette rows, so the skin decides the
            // token and the binding repaints on Ctrl+T.
            color: talkCell.live ? Skin.talkLive : Skin.talkRest
            radius: 4
            Text {
                id: takeVoiceText
                objectName: "memoriesTakeVoice"
                anchors.centerIn: parent
                // Talk becomes a visible Stop control with a timer while a
                // take records. "Stop" is a bind, never a literal; the M:SS
                // count is live content, not chrome.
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

    // memories-layout-1002: Add photos is the next row, one control, the full
    // width of the page inset. It calls Capture.importPhotos() and is not
    // repeated per day. It is not a navy pill: ink text on the kraft ground
    // with a navy border.
    Rectangle {
        id: addRow
        objectName: "memoriesAddRow"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: Theme.pageInset
        anchors.rightMargin: Theme.pageInset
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
            // The system picker, never the in-app import sheet.
            onClicked: Capture.importPhotos()
        }
    }

    // Kind filter on the same page (Brief 18 K26 / TP-21 §5.5).
    // memories-layout-1002: four equal columns on their own line, about 44px
    // tall, never sized to their text. The selected cell is a navy fill with
    // kraft text; unselected cells read full-strength ink.
    Item {
        id: filterRow
        objectName: "memoriesFilterRow"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: addRow.bottom
        anchors.leftMargin: Theme.pageInset
        anchors.rightMargin: Theme.pageInset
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
                // Four equal cells on a 400px page leave about 81px each.
                // "Library" at Theme.sp(18) is 126px and overflows the cell.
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
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: Theme.pageInset
        anchors.rightMargin: Theme.pageInset
        anchors.top: filterRow.visible ? filterRow.bottom
            : (addRow.visible ? addRow.bottom
            : (takeRow.visible ? takeRow.bottom : parent.top))
        anchors.topMargin: 8
        anchors.bottom: parent.bottom
        spacing: 8

        // "Nothing captured." parks under the take row, full width, ahead of
        // the Drive offer. memories-layout-1002 fix (review finding 2): with
        // an empty library no day line exists, so when the trash still holds
        // memories the same 44px can rides the end of this line - the only
        // way left to open the bin and restore the last deleted memory. The
        // Loader keeps the can absent, not merely invisible, whenever the
        // trash is empty or the library has rows (the first day line carries
        // it then), and the line keeps the text's height while it is absent.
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
                // Reachable restore (review finding 2): the can exists only
                // for a non-empty trash on an empty library; every other
                // trash state is covered by the first day line's can.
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

        // While the bin is open the toggle row says Back via the existing
        // backLabel bind, so the traveler is never stranded on the bin. The
        // can drawing itself lives at the end of the first day line.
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

        Flickable {
            id: library
            objectName: "memoriesList"
            property var model: Memories.items
            visible: !Memories.trashOpen
            width: parent.width
            // The photo list's bottom clears the Drive offer: the flickable
            // gives up the offer's height plus one gap, and hugs its content
            // when the library is short, so the offer sits right under
            // "Nothing captured." on an empty library.
            height: Math.min(
                parent.height - y - (driveOffer.visible
                    ? driveOffer.height + parent.spacing : 0),
                Math.max(grid.implicitHeight, 0))
            contentWidth: width
            contentHeight: grid.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Flow {
                id: grid
                objectName: "memoriesGrid"
                width: library.width
                spacing: 4

                // Brief 27 PR 3. The voyage retrospective is the list's first
                // row: the trip's own answer, above the first day header. The
                // screen owns its visibility — a live voyage and a closed bin
                // — and never showingEmpty: an empty library with a live
                // voyage still paints the card. The bind keeps the card
                // hidden and a positioner skips a hidden row, so an
                // unavailable voyage costs the list nothing.
                VoyageStatsCard {
                    objectName: "voyageStatsCard"
                    visible: Memories.voyageStatsAvailable && !Memories.trashOpen
                }

                Repeater {
                    model: Memories.items
                    delegate: Item {
                        id: row
                        required property int index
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
                        // memories-layout-1002: a day header is one 32px line,
                        // not a 64px band.
                        height: row.isHeader ? 32 : row.tile

                Text {
                    id: dayHeader
                    objectName: "memoriesDayTitle"
                    visible: row.isHeader
                    anchors.verticalCenter: parent.verticalCenter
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

                // The bin's toggle is the can at the end of the first day line
                // (memories-layout-1002, finding 8): a 44px target drawing the
                // can in the colour-blind-safe vermilion, never the word
                // Trash. It shows only while the trash exists.
                Canvas {
                    id: can
                    objectName: "memoriesCan"
                    visible: row.isHeader && row.index === 0
                        && !Memories.trashOpen && Memories.trashCount > 0
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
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

                // Share on the day header (fail-closed via shareDayEnabled),
                // left of the can on the first line.
                Text {
                    objectName: "memoriesShareDay"
                    visible: row.isHeader && !Memories.trashOpen && Memories.shareDayEnabled
                    anchors.right: can.visible ? can.left : parent.right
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

        // Product-spec 14.6, reshaped by memories-layout-1002. The Drive backup
        // offer sits in the layout under the photos - under "Nothing
        // captured." on an empty library - and the list's bottom clears it, so
        // it never paints over the take verbs, the filters, or the grid. Two
        // controls and two honest lines, every word a ViewModel bind - not one
        // QML literal. Not now stores the decline and the same two controls
        // remain; the space line informs and never blocks a take.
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
                // A saved account retires both controls. Not now leaves them up.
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
