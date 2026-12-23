pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Prepare

Flickable {
    id: panel
    objectName: "wardrobePanel"
    contentWidth: width
    contentHeight: contentColumn.implicitHeight + 2 * Theme.pageMargin
    clip: true
    boundsBehavior: Flickable.StopAtBounds

    property string chosenCategory: "top"
    property string chosenFormality: "casual"
    property string chosenWarmth: "mild"
    property bool likenessConsentGranted: false

    Column {
        id: contentColumn
        readonly property real colWidth: Math.min(panel.width, Theme.contentMaxWidth) - 2 * Theme.pageMargin
        x: Math.round((panel.width - colWidth) / 2)
        y: Theme.pageMargin
        width: colWidth
        spacing: 12

        Text {
            width: parent.width
            text: Prepare.wardrobeHeaderLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(16)
            font.bold: true
        }

        // Quota coverage bar + summary
        Rectangle {
            width: parent.width
            height: quotaCol.implicitHeight + 18
            radius: 8
            color: Skin.card
            border.color: Skin.rule
            border.width: 1

            Column {
                id: quotaCol
                anchors.centerIn: parent
                width: parent.width - 20
                spacing: 6

                Text {
                    objectName: "wardrobeQuotaText"
                    width: parent.width
                    text: Prepare.wardrobeQuotaLine
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    font.bold: true
                    wrapMode: Text.WordWrap
                }

                Rectangle {
                    id: quotaTrack
                    width: parent.width
                    height: 8
                    radius: 4
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.margins: 1
                        radius: 3
                        width: Prepare.wardrobeQuotaRatio * Math.max(0, quotaTrack.width - 2)
                        color: Skin.luggageRoomy
                    }
                }
            }
        }

        // Add garment + bulk folder import
        Rectangle {
            width: parent.width
            height: addGarmentCol.implicitHeight + 20
            radius: 8
            color: Skin.card
            border.color: Skin.rule
            border.width: 1

            Column {
                id: addGarmentCol
                anchors.centerIn: parent
                width: parent.width - 20
                spacing: 8

                Row {
                    spacing: 6
                    Repeater {
                        model: Prepare.formalityChoices
                        delegate: Rectangle {
                            id: formChip
                            required property string modelData
                            width: formLbl.implicitWidth + 14
                            height: Math.max(28, Math.ceil(Theme.sp(22)))
                            radius: 12
                            color: panel.chosenFormality === formChip.modelData
                                ? Skin.tabChoiceOn : Skin.tabChoiceOff
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                id: formLbl
                                anchors.centerIn: parent
                                text: formChip.modelData
                                color: panel.chosenFormality === formChip.modelData
                                    ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(11)
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: panel.chosenFormality = formChip.modelData
                            }
                        }
                    }
                }

                Row {
                    spacing: 6
                    Repeater {
                        model: Prepare.warmthChoices
                        delegate: Rectangle {
                            id: warmChip
                            required property string modelData
                            width: warmLbl.implicitWidth + 14
                            height: Math.max(28, Math.ceil(Theme.sp(22)))
                            radius: 12
                            color: panel.chosenWarmth === warmChip.modelData
                                ? Skin.tabChoiceOn : Skin.tabChoiceOff
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                id: warmLbl
                                anchors.centerIn: parent
                                text: warmChip.modelData
                                color: panel.chosenWarmth === warmChip.modelData
                                    ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(11)
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: panel.chosenWarmth = warmChip.modelData
                            }
                        }
                    }
                }

                Item {
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: addGarmentBtn.left
                        anchors.rightMargin: 8
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        radius: 6
                        color: Skin.kraft
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            visible: garmentNameIn.text.length === 0
                            text: Prepare.wardrobeNamePlaceholder
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        TextInput {
                            id: garmentNameIn
                            objectName: "wardrobeNameInput"
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            clip: true
                        }
                    }

                    Rectangle {
                        id: addGarmentBtn
                        objectName: "wardrobeAddBtn"
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: addGarmentLbl.implicitWidth + 16
                        radius: 6
                        color: Skin.actionButtonOn
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: addGarmentLbl
                            anchors.centerIn: parent
                            text: Prepare.wardrobeAddLabel
                            color: Skin.actionButtonOnText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            font.bold: true
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                if (garmentNameIn.text.trim().length > 0) {
                                    Prepare.addWardrobeGarment(garmentNameIn.text,
                                                               panel.chosenCategory,
                                                               panel.chosenFormality,
                                                               panel.chosenWarmth)
                                    garmentNameIn.text = ""
                                }
                            }
                        }
                    }
                }

                Item {
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: importFolderBtn.left
                        anchors.rightMargin: 8
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        radius: 6
                        color: Skin.kraft
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            visible: folderPathIn.text.length === 0
                            text: Prepare.wardrobeFolderPlaceholder
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        TextInput {
                            id: folderPathIn
                            objectName: "wardrobeFolderInput"
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            clip: true
                        }
                    }

                    Rectangle {
                        id: importFolderBtn
                        objectName: "wardrobeImportBtn"
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: importLbl.implicitWidth + 16
                        radius: 6
                        color: Skin.kraft
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: importLbl
                            anchors.centerIn: parent
                            text: Prepare.wardrobeImportLabel
                            color: Skin.navy
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            font.bold: true
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                if (folderPathIn.text.trim().length > 0) {
                                    Prepare.importWardrobeFolder(folderPathIn.text)
                                    folderPathIn.text = ""
                                }
                            }
                        }
                    }
                }
            }
        }

        // Likeness consent toggle for Try-On
        Rectangle {
            objectName: "wardrobeConsentToggle"
            width: consentText.implicitWidth + 20
            height: Math.max(30, Math.ceil(Theme.sp(24)))
            radius: 14
            color: panel.likenessConsentGranted ? Skin.tabChoiceOn : Skin.tabChoiceOff
            border.color: Skin.rule
            border.width: 1

            Text {
                id: consentText
                anchors.centerIn: parent
                text: Prepare.wardrobeConsentLabel
                color: panel.likenessConsentGranted ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
            }

            MouseArea {
                anchors.fill: parent
                onClicked: panel.likenessConsentGranted = !panel.likenessConsentGranted
            }
        }

        Text {
            objectName: "wardrobeTryOnRefusal"
            width: parent.width
            visible: Prepare.wardrobeTryOnRefusalLine.length > 0
            text: Prepare.wardrobeTryOnRefusalLine
            color: Skin.penRed
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(11)
            wrapMode: Text.WordWrap
        }

        Text {
            objectName: "wardrobeEmptyText"
            width: parent.width
            visible: Prepare.wardrobeItems.length === 0
            text: Prepare.wardrobeEmptyLine
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(13)
        }

        Repeater {
            model: Prepare.wardrobeItems
            delegate: Rectangle {
                id: wCard
                required property int index
                required property var modelData

                objectName: "wardrobeCard" + index
                width: contentColumn.width
                height: wCol.implicitHeight + 18
                radius: 8
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Column {
                    id: wCol
                    anchors.centerIn: parent
                    width: parent.width - 20
                    spacing: 6

                    Text {
                        width: parent.width
                        text: String(wCard.modelData.titleLine)
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.bold: true
                        wrapMode: Text.WordWrap
                    }

                    Text {
                        width: parent.width
                        text: String(wCard.modelData.metaLine)
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                    }

                    Flow {
                        width: parent.width
                        spacing: 6

                        Rectangle {
                            width: wLockLbl.implicitWidth + 12
                            height: Math.max(26, Math.ceil(Theme.sp(20)))
                            radius: 6
                            color: Boolean(wCard.modelData.locked) ? Skin.tabChoiceOn : Skin.tabChoiceOff
                            border.color: Skin.rule
                            border.width: 1
                            Text {
                                id: wLockLbl
                                anchors.centerIn: parent
                                text: Boolean(wCard.modelData.locked)
                                    ? Prepare.wardrobeLockedLabel : Prepare.wardrobeLockLabel
                                color: Boolean(wCard.modelData.locked)
                                    ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(10)
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: Prepare.toggleWardrobeLock(String(wCard.modelData.id))
                            }
                        }

                        Rectangle {
                            objectName: "wardrobeTryOnBtn" + wCard.index
                            width: wTryLbl.implicitWidth + 12
                            height: Math.max(26, Math.ceil(Theme.sp(20)))
                            radius: 6
                            color: Skin.kraft
                            border.color: Skin.rule
                            border.width: 1
                            Text {
                                id: wTryLbl
                                anchors.centerIn: parent
                                text: Prepare.wardrobeTryOnActionLabel
                                color: Skin.navy
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(10)
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: Prepare.queueWardrobeTryOn(String(wCard.modelData.id),
                                                                      panel.likenessConsentGranted)
                            }
                        }

                        Rectangle {
                            width: rejWarmLbl.implicitWidth + 12
                            height: Math.max(26, Math.ceil(Theme.sp(20)))
                            radius: 6
                            color: Skin.kraft
                            border.color: Skin.rule
                            border.width: 1
                            Text {
                                id: rejWarmLbl
                                anchors.centerIn: parent
                                text: Prepare.rejectWarmLabel
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(10)
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: Prepare.rejectWardrobeGarment(String(wCard.modelData.id), "too_warm")
                            }
                        }

                        Rectangle {
                            width: rejFormLbl.implicitWidth + 12
                            height: Math.max(26, Math.ceil(Theme.sp(20)))
                            radius: 6
                            color: Skin.kraft
                            border.color: Skin.rule
                            border.width: 1
                            Text {
                                id: rejFormLbl
                                anchors.centerIn: parent
                                text: Prepare.rejectFormalLabel
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(10)
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: Prepare.rejectWardrobeGarment(String(wCard.modelData.id), "too_formal")
                            }
                        }

                        Rectangle {
                            width: rejUncLbl.implicitWidth + 12
                            height: Math.max(26, Math.ceil(Theme.sp(20)))
                            radius: 6
                            color: Skin.kraft
                            border.color: Skin.rule
                            border.width: 1
                            Text {
                                id: rejUncLbl
                                anchors.centerIn: parent
                                text: Prepare.rejectUncomfortableLabel
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(10)
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: Prepare.rejectWardrobeGarment(String(wCard.modelData.id), "uncomfortable")
                            }
                        }

                        Rectangle {
                            width: rejLatLbl.implicitWidth + 12
                            height: Math.max(26, Math.ceil(Theme.sp(20)))
                            radius: 6
                            color: Skin.kraft
                            border.color: Skin.rule
                            border.width: 1
                            Text {
                                id: rejLatLbl
                                anchors.centerIn: parent
                                text: Prepare.rejectSaveLaterLabel
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(10)
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: Prepare.rejectWardrobeGarment(String(wCard.modelData.id), "save_for_later")
                            }
                        }

                        Rectangle {
                            width: wRemLbl.implicitWidth + 12
                            height: Math.max(26, Math.ceil(Theme.sp(20)))
                            radius: 6
                            color: Skin.kraft
                            border.color: Skin.rule
                            border.width: 1
                            Text {
                                id: wRemLbl
                                anchors.centerIn: parent
                                text: Prepare.removeActionLabel
                                color: Skin.penRed
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(10)
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: Prepare.removeWardrobeGarment(String(wCard.modelData.id))
                            }
                        }
                    }
                }
            }
        }

        // Occasion outfits
        Text {
            width: parent.width
            text: Prepare.wardrobeOutfitsHeaderLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(15)
            font.bold: true
        }

        Item {
            width: parent.width
            height: Math.max(32, Math.ceil(Theme.sp(26)))

            Rectangle {
                anchors.left: parent.left
                anchors.right: assignOutfitBtn.left
                anchors.rightMargin: 8
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    visible: occasionIn.text.length === 0
                    text: Prepare.wardrobeOccasionPlaceholder
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                }

                TextInput {
                    id: occasionIn
                    objectName: "wardrobeOccasionInput"
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    verticalAlignment: TextInput.AlignVCenter
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    clip: true
                }
            }

            Rectangle {
                id: assignOutfitBtn
                objectName: "wardrobeAssignOutfitBtn"
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: assignLbl.implicitWidth + 16
                radius: 6
                color: Skin.actionButtonOn
                border.color: Skin.rule
                border.width: 1

                Text {
                    id: assignLbl
                    anchors.centerIn: parent
                    text: Prepare.wardrobeAssignOutfitLabel
                    color: Skin.actionButtonOnText
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        Prepare.assignRecommendedOutfit("2026-10-05",
                                                        occasionIn.text,
                                                        panel.chosenFormality)
                        occasionIn.text = ""
                    }
                }
            }
        }

        Repeater {
            model: Prepare.outfitRows
            delegate: Rectangle {
                id: outCard
                required property var modelData
                width: contentColumn.width
                height: outCol.implicitHeight + 14
                radius: 8
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Column {
                    id: outCol
                    anchors.centerIn: parent
                    width: parent.width - 20
                    spacing: 3

                    Text {
                        width: parent.width
                        text: String(outCard.modelData.headline)
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: true
                    }

                    Text {
                        width: parent.width
                        text: String(outCard.modelData.itemsLine)
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }

        // Dad2023 Try-On Queue
        Column {
            width: parent.width
            spacing: 6
            visible: Prepare.tryOnRows.length > 0

            Text {
                width: parent.width
                text: Prepare.wardrobeTryOnHeaderLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(15)
                font.bold: true
            }

            Repeater {
                model: Prepare.tryOnRows
                delegate: Rectangle {
                    id: tryRow
                    required property var modelData
                    width: contentColumn.width
                    height: tryText.implicitHeight + 14
                    radius: 6
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: tryText
                        anchors.centerIn: parent
                        width: parent.width - 20
                        text: String(tryRow.modelData.statusLine)
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }

        // Opt-in Private Couple Module (hidden by default until explicitly enabled)
        Rectangle {
            objectName: "coupleScopeToggle"
            width: coupleToggleLbl.implicitWidth + 20
            height: Math.max(30, Math.ceil(Theme.sp(24)))
            radius: 14
            color: Prepare.coupleScopeEnabled ? Skin.tabChoiceOn : Skin.tabChoiceOff
            border.color: Skin.rule
            border.width: 1

            Text {
                id: coupleToggleLbl
                anchors.centerIn: parent
                text: Prepare.coupleModuleToggleLabel
                color: Prepare.coupleScopeEnabled ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
            }

            MouseArea {
                anchors.fill: parent
                onClicked: Prepare.coupleScopeEnabled = !Prepare.coupleScopeEnabled
            }
        }

        Rectangle {
            objectName: "privateCoupleSection"
            visible: Prepare.coupleScopeEnabled
            width: parent.width
            height: coupleCol.implicitHeight + 20
            radius: 8
            color: Skin.card
            border.color: Skin.rule
            border.width: 1

            Column {
                id: coupleCol
                anchors.centerIn: parent
                width: parent.width - 20
                spacing: 8

                Rectangle {
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 6
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        visible: coupleNameIn.text.length === 0
                        text: Prepare.wardrobeNamePlaceholder
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }

                    TextInput {
                        id: coupleNameIn
                        objectName: "coupleNameInput"
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        verticalAlignment: TextInput.AlignVCenter
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        clip: true
                    }
                }

                Rectangle {
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 6
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        visible: coupleNotesIn.text.length === 0
                        text: Prepare.coupleNotesPlaceholder
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }

                    TextInput {
                        id: coupleNotesIn
                        objectName: "coupleNotesInput"
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        verticalAlignment: TextInput.AlignVCenter
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        clip: true
                    }
                }

                Rectangle {
                    objectName: "coupleSaveBtn"
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 6
                    color: Skin.actionButtonOn
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: Prepare.coupleSaveLabel
                        color: Skin.actionButtonOnText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.bold: true
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            if (coupleNameIn.text.trim().length > 0) {
                                Prepare.addPrivateCoupleGarment(coupleNameIn.text,
                                                                "evening",
                                                                coupleNotesIn.text)
                                coupleNameIn.text = ""
                                coupleNotesIn.text = ""
                            }
                        }
                    }
                }

                Repeater {
                    model: Prepare.privateCoupleItems
                    delegate: Rectangle {
                        id: pCard
                        required property var modelData
                        width: coupleCol.width
                        height: pInner.implicitHeight + 12
                        radius: 6
                        color: Skin.kraft
                        border.color: Skin.rule
                        border.width: 1

                        Column {
                            id: pInner
                            anchors.centerIn: parent
                            width: parent.width - 16
                            spacing: 2

                            Text {
                                width: parent.width
                                text: String(pCard.modelData.titleLine)
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                                font.bold: true
                            }

                            Text {
                                width: parent.width
                                text: String(pCard.modelData.notesLine)
                                color: Skin.muted
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(11)
                                wrapMode: Text.WordWrap
                            }
                        }
                    }
                }
            }
        }
    }
}
