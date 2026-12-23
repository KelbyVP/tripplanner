pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories

Item {
    id: albumsView
    objectName: "memoriesAlbumsView"

    property int selectedItemIndex: 0
    property string pendingAudience: "couple"

    readonly property real columnWidth: Math.min(width, Theme.contentMaxWidth)
    readonly property real columnX: Math.round((width - columnWidth) / 2)

    Shortcut {
        sequence: "Alt+Up"
        enabled: albumsView.visible && Memories.activeAlbumId.length > 0 && albumsView.selectedItemIndex > 0
        onActivated: {
            if (Memories.moveAlbumItem(Memories.activeAlbumId,
                                       albumsView.selectedItemIndex,
                                       albumsView.selectedItemIndex - 1)) {
                albumsView.selectedItemIndex = albumsView.selectedItemIndex - 1
            }
        }
    }

    Shortcut {
        sequence: "Alt+Down"
        enabled: albumsView.visible && Memories.activeAlbumId.length > 0
            && albumsView.selectedItemIndex >= 0
            && albumsView.selectedItemIndex + 1 < albumItemsList.count
        onActivated: {
            if (Memories.moveAlbumItem(Memories.activeAlbumId,
                                       albumsView.selectedItemIndex,
                                       albumsView.selectedItemIndex + 1)) {
                albumsView.selectedItemIndex = albumsView.selectedItemIndex + 1
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: albumsCol.implicitHeight + Theme.pageInset * 2
        clip: true

        Column {
            id: albumsCol
            x: albumsView.columnX + Theme.pageInset
            y: 12
            width: albumsView.columnWidth - Theme.pageInset * 2
            spacing: 10

            Row {
                width: parent.width
                spacing: 8

                Rectangle {
                    readonly property bool active: albumsView.pendingAudience === "couple"
                    width: (parent.width - 16) / 3
                    height: Math.max(34, Math.ceil(Theme.sp(26)))
                    radius: 17
                    color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        anchors.centerIn: parent
                        text: Memories.coupleScopeLabel
                        color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: parent.active
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: albumsView.pendingAudience = "couple"
                    }
                }

                Rectangle {
                    readonly property bool active: albumsView.pendingAudience === "group"
                    width: (parent.width - 16) / 3
                    height: Math.max(34, Math.ceil(Theme.sp(26)))
                    radius: 17
                    color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        anchors.centerIn: parent
                        text: Memories.groupAudienceLabel
                        color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: parent.active
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: albumsView.pendingAudience = "group"
                    }
                }

                Rectangle {
                    readonly property bool active: albumsView.pendingAudience === "public_safe"
                    width: (parent.width - 16) / 3
                    height: Math.max(34, Math.ceil(Theme.sp(26)))
                    radius: 17
                    color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        anchors.centerIn: parent
                        text: Memories.publicAudienceLabel
                        color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: parent.active
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: albumsView.pendingAudience = "public_safe"
                    }
                }
            }

            Row {
                width: parent.width
                spacing: 8

                Rectangle {
                    width: parent.width - createBtn.width - 8
                    height: Math.max(40, Math.ceil(Theme.sp(30)))
                    radius: 6
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    TextInput {
                        id: albumTitleInput
                        objectName: "albumTitleInput"
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        verticalAlignment: TextInput.AlignVCenter
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        clip: true
                    }
                }

                Rectangle {
                    id: createBtn
                    objectName: "createAlbumBtn"
                    width: Math.max(108, createBtnText.implicitWidth + 20)
                    height: Math.max(40, Math.ceil(Theme.sp(30)))
                    radius: 6
                    color: Skin.actionButtonOn

                    Text {
                        id: createBtnText
                        anchors.centerIn: parent
                        text: Memories.newAlbumLabel
                        color: Skin.actionButtonOnText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            Memories.createAlbum(albumTitleInput.text, albumsView.pendingAudience, "")
                            albumTitleInput.text = ""
                        }
                    }
                }
            }

            Text {
                visible: Memories.albumsList.length === 0
                text: Memories.albumsEmptyLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
            }

            ListView {
                objectName: "albumsPickerList"
                width: parent.width
                height: Memories.albumsList.length > 0 ? Math.max(38, Math.ceil(Theme.sp(30))) : 0
                visible: Memories.albumsList.length > 0
                orientation: ListView.Horizontal
                spacing: 8
                clip: true
                model: Memories.albumsList
                delegate: Rectangle {
                    id: albChip
                    required property var modelData
                    readonly property string albId: albChip.modelData.id
                    readonly property string albTitle: albChip.modelData.title
                    readonly property bool active: albId === Memories.activeAlbumId
                    width: Math.max(110, albChipText.implicitWidth + 20)
                    height: ListView.view.height
                    radius: 18
                    color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: albChipText
                        anchors.centerIn: parent
                        text: albChip.albTitle
                        color: albChip.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: albChip.active
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            albumsView.selectedItemIndex = 0
                            Memories.selectAlbum(albChip.albId)
                        }
                    }
                }
            }

            Column {
                width: parent.width
                spacing: 10
                visible: Memories.activeAlbumId.length > 0

                Text {
                    width: parent.width
                    text: Memories.activeAlbumTitleLine
                    color: Skin.ink
                    font.family: Skin.fontSerif
                    font.pixelSize: Theme.sp(17)
                    font.weight: Font.Bold
                }

                Row {
                    width: parent.width
                    spacing: 8

                    Text {
                        width: parent.width - minusBtn.width - plusBtn.width - curateBtn.width - 24
                        anchors.verticalCenter: parent.verticalCenter
                        text: Memories.albumTargetLine
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        elide: Text.ElideRight
                    }

                    Rectangle {
                        id: minusBtn
                        width: Math.max(40, Math.ceil(Theme.sp(32)))
                        height: Math.max(36, Math.ceil(Theme.sp(28)))
                        radius: 6
                        color: Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1
                        Text {
                            anchors.centerIn: parent
                            text: Memories.targetMinusLabel
                            color: Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.setAlbumTargetLength(
                                Memories.activeAlbumId, Memories.activeAlbumTargetLength - 5)
                        }
                    }

                    Rectangle {
                        id: plusBtn
                        width: Math.max(40, Math.ceil(Theme.sp(32)))
                        height: Math.max(36, Math.ceil(Theme.sp(28)))
                        radius: 6
                        color: Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1
                        Text {
                            anchors.centerIn: parent
                            text: Memories.targetPlusLabel
                            color: Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.setAlbumTargetLength(
                                Memories.activeAlbumId, Memories.activeAlbumTargetLength + 5)
                        }
                    }

                    Rectangle {
                        id: curateBtn
                        objectName: "autoCurateAlbumBtn"
                        width: Math.max(96, curateText.implicitWidth + 18)
                        height: Math.max(36, Math.ceil(Theme.sp(28)))
                        radius: 6
                        color: Skin.actionButtonOn
                        Text {
                            id: curateText
                            anchors.centerIn: parent
                            text: Memories.curateAlbumLabel
                            color: Skin.actionButtonOnText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            font.weight: Font.DemiBold
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.autoPopulateAlbum(Memories.activeAlbumId)
                        }
                    }
                }

                Text {
                    visible: Memories.albumDpiWarningLine.length > 0
                    width: parent.width
                    text: Memories.albumDpiWarningLine
                    color: Skin.penRed
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    font.weight: Font.DemiBold
                    wrapMode: Text.Wrap
                }

                ListView {
                    id: albumItemsList
                    objectName: "activeAlbumItemsList"
                    width: parent.width
                    height: contentHeight
                    interactive: false
                    spacing: 8
                    model: Memories.activeAlbumItems
                    delegate: Rectangle {
                        id: itemRow
                        required property int index
                        required property string id
                        required property string poster
                        required property string caption
                        required property string reasonLine
                        readonly property bool focusedRow: itemRow.index === albumsView.selectedItemIndex
                        width: ListView.view.width
                        height: Math.max(66, Math.ceil(Theme.sp(50)))
                        radius: 6
                        color: focusedRow ? Skin.intownSelected : Skin.intownIdle
                        border.color: focusedRow ? Skin.intownSelectedEdge : Skin.intownIdleEdge
                        border.width: 1

                        Image {
                            id: itemThumb
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            width: 48
                            height: 48
                            source: itemRow.poster
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            visible: itemRow.poster.length > 0
                        }

                        Column {
                            anchors.left: itemThumb.visible ? itemThumb.right : parent.left
                            anchors.leftMargin: 10
                            anchors.right: itemBtns.left
                            anchors.rightMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 2

                            Text {
                                width: parent.width
                                text: itemRow.caption
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(13)
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }

                            Text {
                                width: parent.width
                                visible: itemRow.reasonLine.length > 0
                                text: itemRow.reasonLine
                                color: Skin.navy
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(11)
                                elide: Text.ElideRight
                            }
                        }

                        MouseArea {
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            anchors.right: itemBtns.left
                            onClicked: albumsView.selectedItemIndex = itemRow.index
                        }

                        Row {
                            id: itemBtns
                            anchors.right: parent.right
                            anchors.rightMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 6

                            Rectangle {
                                width: Math.max(58, heroBtnText.implicitWidth + 12)
                                height: Math.max(30, Math.ceil(Theme.sp(22)))
                                radius: 5
                                color: Skin.tabChoiceOff
                                border.color: Skin.rule
                                border.width: 1
                                Text {
                                    id: heroBtnText
                                    anchors.centerIn: parent
                                    text: Memories.setHeroLabel
                                    color: Skin.tabChoiceOffText
                                    font.family: Skin.fontSans
                                    font.pixelSize: Theme.sp(11)
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: Memories.setAlbumHero(Memories.activeAlbumId, itemRow.id)
                                }
                            }

                            Rectangle {
                                width: Math.max(38, upBtnText.implicitWidth + 12)
                                height: Math.max(30, Math.ceil(Theme.sp(22)))
                                radius: 5
                                color: Skin.tabChoiceOff
                                border.color: Skin.rule
                                border.width: 1
                                Text {
                                    id: upBtnText
                                    anchors.centerIn: parent
                                    text: Memories.moveUpLabel
                                    color: Skin.tabChoiceOffText
                                    font.family: Skin.fontSans
                                    font.pixelSize: Theme.sp(11)
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: {
                                        if (itemRow.index > 0) {
                                            Memories.moveAlbumItem(Memories.activeAlbumId,
                                                                   itemRow.index,
                                                                   itemRow.index - 1)
                                            albumsView.selectedItemIndex = itemRow.index - 1
                                        }
                                    }
                                }
                            }

                            Rectangle {
                                width: Math.max(46, downBtnText.implicitWidth + 12)
                                height: Math.max(30, Math.ceil(Theme.sp(22)))
                                radius: 5
                                color: Skin.tabChoiceOff
                                border.color: Skin.rule
                                border.width: 1
                                Text {
                                    id: downBtnText
                                    anchors.centerIn: parent
                                    text: Memories.moveDownLabel
                                    color: Skin.tabChoiceOffText
                                    font.family: Skin.fontSans
                                    font.pixelSize: Theme.sp(11)
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: {
                                        if (itemRow.index + 1 < albumItemsList.count) {
                                            Memories.moveAlbumItem(Memories.activeAlbumId,
                                                                   itemRow.index,
                                                                   itemRow.index + 1)
                                            albumsView.selectedItemIndex = itemRow.index + 1
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                Row {
                    width: parent.width
                    spacing: 8

                    Rectangle {
                        readonly property bool active: Memories.selectedPrintVendor === "blurb_10x8"
                        width: (parent.width - 16) / 3
                        height: Math.max(34, Math.ceil(Theme.sp(26)))
                        radius: 6
                        color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1
                        Text {
                            anchors.centerIn: parent
                            text: Memories.blurbVendorLabel
                            color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.setPrintVendor("blurb_10x8")
                        }
                    }

                    Rectangle {
                        readonly property bool active: Memories.selectedPrintVendor === "lulu_11x85"
                        width: (parent.width - 16) / 3
                        height: Math.max(34, Math.ceil(Theme.sp(26)))
                        radius: 6
                        color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1
                        Text {
                            anchors.centerIn: parent
                            text: Memories.luluVendorLabel
                            color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.setPrintVendor("lulu_11x85")
                        }
                    }

                    Rectangle {
                        readonly property bool active: Memories.selectedPrintVendor === "printique_10x8"
                        width: (parent.width - 16) / 3
                        height: Math.max(34, Math.ceil(Theme.sp(26)))
                        radius: 6
                        color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1
                        Text {
                            anchors.centerIn: parent
                            text: Memories.printiqueVendorLabel
                            color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.setPrintVendor("printique_10x8")
                        }
                    }
                }

                Row {
                    width: parent.width
                    spacing: 8

                    Rectangle {
                        readonly property bool active: Memories.selectedPackVendor === "shutterfly"
                        width: (parent.width - 16) / 3
                        height: Math.max(34, Math.ceil(Theme.sp(26)))
                        radius: 6
                        color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1
                        Text {
                            anchors.centerIn: parent
                            text: Memories.shutterflyVendorLabel
                            color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.setPackVendor("shutterfly")
                        }
                    }

                    Rectangle {
                        readonly property bool active: Memories.selectedPackVendor === "mixbook"
                        width: (parent.width - 16) / 3
                        height: Math.max(34, Math.ceil(Theme.sp(26)))
                        radius: 6
                        color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1
                        Text {
                            anchors.centerIn: parent
                            text: Memories.mixbookVendorLabel
                            color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.setPackVendor("mixbook")
                        }
                    }

                    Rectangle {
                        readonly property bool active: Memories.selectedPackVendor === "artifact_uprising"
                        width: (parent.width - 16) / 3
                        height: Math.max(34, Math.ceil(Theme.sp(26)))
                        radius: 6
                        color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1
                        Text {
                            anchors.centerIn: parent
                            text: Memories.artifactVendorLabel
                            color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.setPackVendor("artifact_uprising")
                        }
                    }
                }

                Row {
                    width: parent.width
                    spacing: 8

                    Rectangle {
                        objectName: "exportPrintPdfBtn"
                        width: (parent.width - 8) / 2
                        height: Math.max(40, Math.ceil(Theme.sp(30)))
                        radius: 6
                        color: Skin.actionButtonOn
                        Text {
                            anchors.centerIn: parent
                            text: Memories.exportPdfLabel
                            color: Skin.actionButtonOnText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(13)
                            font.weight: Font.DemiBold
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.exportActivePrintPdf()
                        }
                    }

                    Rectangle {
                        objectName: "exportEditorPackBtn"
                        width: (parent.width - 8) / 2
                        height: Math.max(40, Math.ceil(Theme.sp(30)))
                        radius: 6
                        color: Skin.actionButtonOn
                        Text {
                            anchors.centerIn: parent
                            text: Memories.exportPackLabel
                            color: Skin.actionButtonOnText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(13)
                            font.weight: Font.DemiBold
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.exportActiveEditorPack()
                        }
                    }
                }

                Row {
                    width: parent.width
                    spacing: 8

                    Rectangle {
                        objectName: "exportWebAlbumBtn"
                        width: (parent.width - 8) / 2
                        height: Math.max(40, Math.ceil(Theme.sp(30)))
                        radius: 6
                        color: Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1
                        Text {
                            anchors.centerIn: parent
                            text: Memories.exportWebLabel
                            color: Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(13)
                            font.weight: Font.DemiBold
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.exportActiveWebAlbum()
                        }
                    }

                    Rectangle {
                        objectName: "revokeWebAlbumBtn"
                        width: (parent.width - 8) / 2
                        height: Math.max(40, Math.ceil(Theme.sp(30)))
                        radius: 6
                        color: Skin.tabChoiceOff
                        border.color: Skin.penRed
                        border.width: 1
                        Text {
                            anchors.centerIn: parent
                            text: Memories.revokeWebLabel
                            color: Skin.penRed
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(13)
                            font.weight: Font.DemiBold
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.revokeActiveWebAlbum()
                        }
                    }
                }

                Text {
                    visible: Memories.albumExportStatusLine.length > 0
                    width: parent.width
                    text: Memories.albumExportStatusLine
                    color: Skin.navy
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    font.weight: Font.DemiBold
                }
            }
        }
    }
}
