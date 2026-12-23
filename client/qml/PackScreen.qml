pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

// Packing checklist and offline builder. Every string arrives finished from Pack.
Item {
    id: screen
    objectName: "packScreen"
    readonly property bool showingEmpty: Pack.isEmpty

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    JournalGrain {
        anchors.fill: parent
    }

    Text {
        id: emptyPlateText
        objectName: "packEmpty"
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -44
        width: parent.width - 48
        horizontalAlignment: Text.AlignHCenter
        visible: screen.showingEmpty
        text: Pack.emptyLine
        color: Skin.muted
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
    }

    Column {
        anchors.top: emptyPlateText.bottom
        anchors.topMargin: 14
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(parent.width - 2 * Theme.pageInset, Theme.contentMaxWidth)
        visible: screen.showingEmpty
        spacing: 10

        Rectangle {
            objectName: "packGenerateEmptyBtn"
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(parent.width, emptyGenLabel.implicitWidth + 32)
            height: Math.max(36, Math.ceil(Theme.sp(30)))
            radius: 6
            color: Skin.actionButtonOn
            border.color: Skin.rule
            border.width: 1

            Text {
                id: emptyGenLabel
                anchors.centerIn: parent
                text: Pack.generatePlanLabel
                color: Skin.actionButtonOnText
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                font.bold: true
            }

            MouseArea {
                anchors.fill: parent
                onClicked: Pack.generateOfflinePlan()
            }
        }
    }

    Column {
        id: mainColumn
        anchors.fill: parent
        anchors.leftMargin: Theme.pageInset
        anchors.rightMargin: Theme.pageInset
        anchors.topMargin: 8
        visible: !screen.showingEmpty
        spacing: 8

        Item {
            width: parent.width
            height: Math.max(32, Math.ceil(Theme.sp(26)))
            visible: Pack.travelerLabel.length > 0

            Text {
                objectName: "packTraveler"
                anchors.fill: parent
                verticalAlignment: Text.AlignVCenter
                text: Pack.travelerLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)

                MouseArea {
                    objectName: "packTravelerTap"
                    anchors.fill: parent
                    enabled: Pack.hasOtherTraveler
                    onClicked: Pack.switchTraveler()
                }
            }
        }

        Text {
            objectName: "packWriteMessage"
            width: parent.width
            text: Pack.writeMessage
            color: Skin.rule
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            visible: Pack.writeMessage.length > 0
        }

        Item {
            width: parent.width
            height: Math.max(34, Math.ceil(Theme.sp(28)))

            Text {
                objectName: "packTake"
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: Pack.takeLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
            }

            Text {
                objectName: "packWeightEstimate"
                anchors.right: regenBtn.left
                anchors.rightMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                text: Pack.estimatedWeightLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
            }

            Rectangle {
                id: regenBtn
                objectName: "packGenerateBtn"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: regenLabel.implicitWidth + 18
                height: Math.max(32, Math.ceil(Theme.sp(26)))
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Text {
                    id: regenLabel
                    anchors.centerIn: parent
                    text: Pack.generatePlanLabel
                    color: Skin.navy
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    font.bold: true
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: Pack.generateOfflinePlan()
                }
            }
        }

        Column {
            id: quickAddBlock
            width: parent.width
            spacing: 6

            Flickable {
                width: parent.width
                height: Math.max(30, Math.ceil(Theme.sp(24)))
                contentWidth: catRow.implicitWidth
                clip: true
                boundsBehavior: Flickable.StopAtBounds

                Row {
                    id: catRow
                    spacing: 6

                    Repeater {
                        model: Pack.categoryChoices
                        delegate: Rectangle {
                            id: catChip
                            required property string modelData
                            width: catChipText.implicitWidth + 14
                            height: Math.max(28, Math.ceil(Theme.sp(22)))
                            radius: 12
                            color: Pack.selectedCategory === catChip.modelData ? Skin.tabChoiceOn : Skin.tabChoiceOff
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                id: catChipText
                                anchors.centerIn: parent
                                text: catChip.modelData
                                color: Pack.selectedCategory === catChip.modelData ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(11)
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: Pack.selectedCategory = catChip.modelData
                            }
                        }
                    }
                }
            }

            Item {
                width: parent.width
                height: Math.max(34, Math.ceil(Theme.sp(28)))

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: addCustomBtn.left
                    anchors.rightMargin: 8
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    radius: 6
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        visible: customInput.text.length === 0
                        text: Pack.customPlaceholderLabel
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                    }

                    TextInput {
                        id: customInput
                        objectName: "packCustomInput"
                        anchors.fill: parent
                        anchors.leftMargin: 10
                        anchors.rightMargin: 10
                        verticalAlignment: TextInput.AlignVCenter
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        clip: true
                        onTextChanged: Pack.checkProhibitedItem(text)
                        onAccepted: {
                            if (text.trim().length > 0) {
                                Pack.addCustomItem(text, Pack.selectedCategory)
                                text = ""
                            }
                        }
                    }
                }

                Rectangle {
                    id: addCustomBtn
                    objectName: "packAddCustomBtn"
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    width: addCustomText.implicitWidth + 20
                    radius: 6
                    color: Skin.actionButtonOn
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: addCustomText
                        anchors.centerIn: parent
                        text: Pack.addCustomLabel
                        color: Skin.actionButtonOnText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: true
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            if (customInput.text.trim().length > 0) {
                                Pack.addCustomItem(customInput.text, Pack.selectedCategory)
                                customInput.text = ""
                            }
                        }
                    }
                }
            }

            Text {
                objectName: "packProhibitedWarning"
                width: parent.width
                visible: Pack.prohibitedWarningLine.length > 0
                text: Pack.prohibitedWarningLine
                color: Skin.penRed
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
                wrapMode: Text.WordWrap
            }
        }

        ListView {
            id: list
            objectName: "packList"
            width: parent.width
            height: Math.max(0, parent.height - y)
            clip: true
            model: Pack.lines
            boundsBehavior: Flickable.StopAtBounds

            header: Column {
                width: list.width
                spacing: 8

                Text {
                    objectName: "packGapBanner"
                    width: parent.width
                    text: Pack.gapBanner
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    visible: Pack.gapCount > 0
                }

                Repeater {
                    model: Pack.gaps
                    delegate: Text {
                        required property string reason
                        required property string whyLead
                        required property string whyRest
                        width: list.width
                        text: reason
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        wrapMode: Text.WordWrap
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Pack.openWhy(whyLead, whyRest)
                        }
                    }
                }
            }

            footer: Column {
                width: list.width
                spacing: 4
                Text {
                    objectName: "packLeave"
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    verticalAlignment: Text.AlignVCenter
                    text: Pack.leaveLabel
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    MouseArea {
                        anchors.fill: parent
                        onClicked: Pack.toggleLeave()
                    }
                }
                Repeater {
                    model: Pack.leaveOpen ? Pack.leaveOut : []
                    delegate: Text {
                        required property string name
                        width: list.width
                        text: name
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                    }
                }
            }

            delegate: Item {
                id: row
                required property int index
                required property string itemId
                required property string name
                required property bool packed
                required property bool worn
                required property bool locked
                required property bool isCustom
                required property int coverCount
                required property string whyLead
                required property string whyRest

                objectName: "packRow" + index
                width: list.width
                height: Math.max(Theme.diaryRowHeight, Math.ceil(Theme.sp(44)))

                MouseArea {
                    objectName: "packRowTap" + row.index
                    anchors.fill: parent
                    z: 0
                    onClicked: {
                        if (Pack.canEdit && !row.worn)
                            Pack.setPacked(row.itemId, !row.packed)
                        else if (row.whyLead.length > 0)
                            Pack.openWhy(row.whyLead, row.whyRest)
                    }
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 24
                    text: row.packed ? "✓" : ""
                    color: Skin.ink
                    font.pixelSize: Theme.sp(16)
                    opacity: (!Pack.canEdit || row.worn) ? 0.4 : 1
                }

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.leftMargin: 28
                    anchors.right: countLabel.left
                    anchors.rightMargin: 8
                    text: row.name
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(16)
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }

                Text {
                    id: countLabel
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.right: lockBtn.left
                    anchors.rightMargin: 6
                    text: row.coverCount
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                }

                Rectangle {
                    id: lockBtn
                    objectName: "packLockBtn" + row.index
                    z: 2
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.right: removeBtn.visible ? removeBtn.left : whyHit.left
                    anchors.rightMargin: 4
                    width: lockText.implicitWidth + 12
                    height: Math.max(28, Math.ceil(Theme.sp(22)))
                    radius: 6
                    color: row.locked ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: lockText
                        anchors.centerIn: parent
                        text: row.locked ? Pack.unlockItemLabel : Pack.lockItemLabel
                        color: row.locked ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(10)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Pack.toggleItemLocked(row.itemId)
                    }
                }

                Rectangle {
                    id: removeBtn
                    objectName: "packRemoveBtn" + row.index
                    z: 2
                    visible: row.isCustom
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.right: whyHit.left
                    anchors.rightMargin: 4
                    width: removeText.implicitWidth + 12
                    height: Math.max(28, Math.ceil(Theme.sp(22)))
                    radius: 6
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: removeText
                        anchors.centerIn: parent
                        text: Pack.removeItemLabel
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(10)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Pack.removeCustomItem(row.itemId)
                    }
                }

                Item {
                    id: whyHit
                    objectName: "packWhyHit" + row.index
                    z: 2
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.right: parent.right
                    width: row.whyLead.length > 0 ? Math.max(32, Math.ceil(Theme.sp(26))) : 0
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    visible: row.whyLead.length > 0

                    Text {
                        id: whyMark
                        objectName: "packWhyMark" + row.index
                        anchors.centerIn: parent
                        text: row.whyLead.length > 0 ? "?" : ""
                        color: Skin.ink
                        opacity: 0.55
                        font.pixelSize: Theme.sp(16)
                    }

                    MouseArea {
                        objectName: "packWhyTap" + row.index
                        anchors.fill: parent
                        onClicked: Pack.openWhy(row.whyLead, row.whyRest)
                    }
                }
            }
        }
    }

    Rectangle {
        objectName: "packWhy"
        visible: Pack.whyLead.length > 0
        anchors.fill: parent
        color: Skin.kraft
        opacity: 0.96
        MouseArea {
            anchors.fill: parent
            onClicked: Pack.closeWhy()
        }
        Column {
            anchors.centerIn: parent
            width: parent.width - 48
            spacing: 8
            Text {
                width: parent.width
                text: Pack.whyLead
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
                wrapMode: Text.WordWrap
            }
            Text {
                width: parent.width
                text: Pack.whyRest
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                wrapMode: Text.WordWrap
                visible: Pack.whyRest.length > 0
            }
        }
    }
}
