pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

// Local captures. Take → stamp → list → open → filter → share.
// Capture writes go through the Capture singleton (Brief 15 host), never a
// second shutter stack under this screen.
Item {
    id: screen
    objectName: "memoriesScreen"
    readonly property bool showingEmpty: !Memories.hasItems && !Memories.trashOpen

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    JournalGrain {
        anchors.fill: parent
    }

    // Primary take actions — clear words, not an icon-only bar under Enroll.
    Row {
        id: takeRow
        objectName: "memoriesTakeRow"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: Theme.pageInset
        anchors.rightMargin: Theme.pageInset
        anchors.topMargin: 8
        spacing: 16
        visible: !Memories.trashOpen
        z: 2

        Text {
            objectName: "memoriesTakePhoto"
            visible: Platform.hasCamera
            text: Memories.photoLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(16)
            font.weight: Font.DemiBold
            MouseArea {
                objectName: "memoriesTakePhotoTap"
                anchors.fill: parent
                anchors.margins: -8
                onClicked: Capture.openCamera()
            }
        }
        Text {
            objectName: "memoriesTakeVideo"
            visible: Platform.hasCamera
            text: Memories.videoLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(16)
            font.weight: Font.DemiBold
            MouseArea {
                objectName: "memoriesTakeVideoTap"
                anchors.fill: parent
                anchors.margins: -8
                onClicked: {
                    Capture.mode = "video"
                    Capture.openCamera()
                }
            }
        }
        Text {
            objectName: "memoriesTakeVoice"
            text: Memories.voiceLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(16)
            font.weight: Font.DemiBold
            MouseArea {
                objectName: "memoriesTakeVoiceTap"
                anchors.fill: parent
                anchors.margins: -8
                onClicked: {
                    if (Capture.state === "recording")
                        Capture.stopVoice()
                    else
                        Capture.startVoice()
                }
            }
        }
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
        visible: !Memories.trashOpen
        z: 2

        Text {
            objectName: "memoriesFilterAll"
            text: Memories.allLabel
            color: Skin.ink
            opacity: Memories.kindFilter.length === 0 ? 1 : 0.45
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(13)
            MouseArea {
                anchors.fill: parent
                anchors.margins: -6
                onClicked: Memories.setKindFilter("")
            }
        }
        Text {
            objectName: "memoriesFilterPhoto"
            text: Memories.photoLabel
            color: Skin.ink
            opacity: Memories.kindFilter === "photo" ? 1 : 0.45
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(13)
            MouseArea {
                anchors.fill: parent
                anchors.margins: -6
                onClicked: Memories.setKindFilter("photo")
            }
        }
        Text {
            objectName: "memoriesFilterVideo"
            text: Memories.videoLabel
            color: Skin.ink
            opacity: Memories.kindFilter === "video" ? 1 : 0.45
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(13)
            MouseArea {
                anchors.fill: parent
                anchors.margins: -6
                onClicked: Memories.setKindFilter("video")
            }
        }
        Text {
            objectName: "memoriesFilterVoice"
            text: Memories.voiceLabel
            color: Skin.ink
            opacity: Memories.kindFilter === "voice" ? 1 : 0.45
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(13)
            MouseArea {
                anchors.fill: parent
                anchors.margins: -6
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
        visible: Memories.hasItems || Memories.searchOpen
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
        objectName: "memoriesEmpty"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: filterRow.visible ? filterRow.bottom : parent.top
        anchors.topMargin: 48
        width: parent.width - 48
        horizontalAlignment: Text.AlignHCenter
        visible: screen.showingEmpty
        text: Memories.emptyLine
        color: Skin.muted
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
    }

    Column {
        anchors.fill: parent
        anchors.leftMargin: Theme.pageInset
        anchors.rightMargin: Theme.pageInset
        anchors.topMargin: (takeRow.visible ? 36 : 0) + (filterRow.visible ? 36 : 0) + 8
        visible: Memories.hasItems || Memories.trashOpen || Memories.trashLabel.length > 0
        spacing: 8

        Text {
            objectName: "memoriesTrashLabel"
            width: parent.width
            text: Memories.trashLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            visible: Memories.trashLabel.length > 0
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

        ListView {
            id: list
            objectName: "memoriesList"
            width: parent.width
            height: parent.height - y
            clip: true
            model: Memories.trashOpen ? Memories.trashItems : Memories.items
            boundsBehavior: Flickable.StopAtBounds

            delegate: Item {
                id: row
                required property string id
                required property string kindLabel
                required property string caption
                required property string poster
                required property string dayDate
                required property bool isHeader
                required property string durationLine
                required property string trashLeaveLine
                required property string whenLine
                required property string placeLine

                width: list.width
                height: row.isHeader ? 48 : 84

                Text {
                    id: dayHeader
                    visible: row.isHeader
                    text: row.dayDate
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                }


                Text {
                    objectName: "memoriesDayAdd"
                    visible: row.isHeader && !Memories.trashOpen
                    anchors.left: dayHeader.right
                    anchors.leftMargin: 12
                    anchors.top: parent.top
                    text: Memories.addPhotosLabel
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    font.weight: Font.DemiBold
                    MouseArea {
                        objectName: "memoriesDayAddTap"
                        anchors.fill: parent
                        anchors.margins: -4
                        // System/gallery picker into THIS day — not in-app camera.
                        onClicked: Capture.importPhotosToDay(row.dayDate)
                    }
                }

                // Share on the day header (fail-closed via shareDayEnabled).
                Text {
                    objectName: "memoriesShareDay"
                    visible: row.isHeader && !Memories.trashOpen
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

                Text {
                    visible: row.isHeader && !Memories.trashOpen && !Memories.shareDayEnabled
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.topMargin: 18
                    text: Memories.shareDayBlockedLine
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                }

                Image {
                    id: thumb
                    objectName: "memoriesRowThumb"
                    visible: !row.isHeader && row.poster.length > 0
                    anchors.left: parent.left
                    anchors.verticalCenter: parent.verticalCenter
                    width: 64
                    height: 64
                    source: row.poster
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    Rectangle {
                        anchors.fill: parent
                        color: "transparent"
                        border.color: Skin.navy
                        border.width: 1
                    }
                }

                Column {
                    visible: !row.isHeader
                    anchors.left: thumb.visible ? thumb.right : parent.left
                    anchors.leftMargin: thumb.visible ? 12 : 0
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2
                    Text {
                        width: parent.width
                        visible: row.trashLeaveLine.length > 0
                            || (row.caption.length > 0 && row.caption !== row.kindLabel)
                        text: row.trashLeaveLine.length > 0 ? row.trashLeaveLine : row.caption
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(16)
                        elide: Text.ElideRight
                    }
                    Text {
                        width: parent.width
                        visible: row.whenLine.length > 0
                        text: row.whenLine
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        elide: Text.ElideRight
                    }
                    Text {
                        width: parent.width
                        visible: row.placeLine.length > 0
                        text: row.placeLine
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        elide: Text.ElideRight
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    enabled: !row.isHeader
                    onClicked: Memories.select(row.id)
                }

                // The thumbnail itself is the tap target for that shot: it
                // sits above the row-wide area so a picture tap always opens
                // the picture, never just the row.
                MouseArea {
                    objectName: "memoriesThumbTap"
                    anchors.left: thumb.left
                    anchors.top: thumb.top
                    width: thumb.width
                    height: thumb.height
                    enabled: thumb.visible
                    onClicked: Memories.select(row.id)
                }

                Text {
                    objectName: "memoriesRestore"
                    visible: Memories.trashOpen && !row.isHeader
                    z: 1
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
                            Memories.select(row.id)
                            Memories.restoreSelected()
                        }
                    }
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
