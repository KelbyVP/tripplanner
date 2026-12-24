pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Today

// TP-15. Traveler day event — create and edit with full occasion metadata.
Popup {
    id: sheet
    objectName: "dayEventSheet"
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    anchors.centerIn: Overlay.overlay
    readonly property real targetCap: Viewport.compact ? 360 : Theme.dialogMaxWidth
    width: Math.min(Overlay.overlay ? Overlay.overlay.width - 24 : sheet.targetCap, sheet.targetCap)
    padding: 16

    property string editingId: ""
    property string lastSavedId: ""
    property string chosenExposure: ""
    property string chosenActivity: ""
    property bool cashRequired: false

    function openNew() {
        sheet.editingId = ""
        timeInput.text = ""
        endInput.text = ""
        nameInput.text = ""
        noteInput.text = ""
        dressInput.text = ""
        costInput.text = ""
        bookingRefInput.text = ""
        sheet.chosenExposure = ""
        sheet.chosenActivity = ""
        sheet.cashRequired = false
        sheet.open()
    }

    function commit() {
        if (!sheet.visible || nameInput.text.trim().length === 0)
            return false
        sheet.lastSavedId = Today.saveRichEvent(sheet.editingId,
                                               timeInput.text,
                                               endInput.text,
                                               nameInput.text,
                                               noteInput.text,
                                               dressInput.text,
                                               sheet.chosenExposure,
                                               sheet.chosenActivity,
                                               costInput.text,
                                               bookingRefInput.text,
                                               sheet.cashRequired)
        sheet.close()
        return true
    }

    function openEdit() {
        sheet.editingId = Today.selectedEventId
        timeInput.text = Today.selectedStartHhmm
        endInput.text = Today.selectedEndHhmm
        nameInput.text = Today.detailName
        noteInput.text = Today.selectedRawNote
        dressInput.text = Today.selectedDressCode
        costInput.text = Today.selectedCost
        bookingRefInput.text = Today.selectedBookingRef
        sheet.chosenExposure = Today.selectedExposure
        sheet.chosenActivity = Today.selectedActivityLevel
        sheet.cashRequired = Today.selectedCashRequired
        sheet.open()
    }

    contentItem: ColumnLayout {
        spacing: Theme.sp(8)

        Text {
            text: sheet.editingId.length > 0 ? Today.editEventLabel : Today.addEventLabel
            color: Skin.ink
            font.family: Skin.fontSerif
            font.pixelSize: Theme.sp(20)
            font.weight: Font.Bold
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.sp(8)

            TextField {
                id: timeInput
                objectName: "dayEventTime"
                Layout.fillWidth: true
                placeholderText: Today.eventTimePlaceholder
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
            }

            TextField {
                id: endInput
                objectName: "dayEventEnd"
                Layout.fillWidth: true
                placeholderText: Today.eventEndPlaceholder
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
            }
        }

        TextField {
            id: nameInput
            objectName: "dayEventName"
            Layout.fillWidth: true
            placeholderText: Today.eventTitlePlaceholder
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
        }

        TextField {
            id: noteInput
            objectName: "dayEventNote"
            Layout.fillWidth: true
            placeholderText: Today.eventNotePlaceholder
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.sp(8)

            TextField {
                id: dressInput
                objectName: "dayEventDress"
                Layout.fillWidth: true
                placeholderText: Today.eventDressPlaceholder
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
            }

            TextField {
                id: costInput
                objectName: "dayEventCost"
                Layout.fillWidth: true
                placeholderText: Today.eventCostPlaceholder
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
            }
        }

        TextField {
            id: bookingRefInput
            objectName: "dayEventBookingRef"
            Layout.fillWidth: true
            placeholderText: Today.eventBookingRefPlaceholder
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(13)
        }

        Flow {
            Layout.fillWidth: true
            spacing: 6

            Repeater {
                model: Today.exposureChoices
                delegate: Rectangle {
                    id: expChip
                    required property string modelData
                    width: expLabel.implicitWidth + 16
                    height: Math.max(28, Math.ceil(Theme.sp(24)))
                    radius: 4
                    color: sheet.chosenExposure === expChip.modelData
                        ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: expLabel
                        anchors.centerIn: parent
                        text: expChip.modelData
                        color: sheet.chosenExposure === expChip.modelData
                            ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: sheet.chosenExposure =
                            (sheet.chosenExposure === expChip.modelData ? "" : expChip.modelData)
                    }
                }
            }
        }

        Flow {
            Layout.fillWidth: true
            spacing: 6

            Repeater {
                model: Today.activityLevelChoices
                delegate: Rectangle {
                    id: actChip
                    required property string modelData
                    width: actLabel.implicitWidth + 16
                    height: Math.max(28, Math.ceil(Theme.sp(24)))
                    radius: 4
                    color: sheet.chosenActivity === actChip.modelData
                        ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: actLabel
                        anchors.centerIn: parent
                        text: actChip.modelData
                        color: sheet.chosenActivity === actChip.modelData
                            ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: sheet.chosenActivity =
                            (sheet.chosenActivity === actChip.modelData ? "" : actChip.modelData)
                    }
                }
            }

            Rectangle {
                objectName: "dayEventCashToggle"
                width: cashLabel.implicitWidth + 18
                height: Math.max(28, Math.ceil(Theme.sp(24)))
                radius: 4
                color: sheet.cashRequired ? Skin.actionButtonOn : Skin.actionButtonOff
                border.color: Skin.rule
                border.width: 1

                Text {
                    id: cashLabel
                    anchors.centerIn: parent
                    text: Today.cashRequiredLabel
                    color: sheet.cashRequired ? Skin.actionButtonOnText : Skin.actionButtonOffText
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: sheet.cashRequired = !sheet.cashRequired
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.sp(8)

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.sp(40)
                radius: 4
                color: Skin.card
                border.color: Skin.rule
                border.width: 1
                Text {
                    anchors.centerIn: parent
                    text: Today.closeLabel
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: sheet.close()
                }
            }

            Rectangle {
                objectName: "dayEventSave"
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.sp(40)
                radius: 4
                color: Skin.navy
                opacity: nameInput.text.trim().length > 0 ? 1.0 : 0.45
                Text {
                    anchors.centerIn: parent
                    text: Today.saveEventLabel
                    color: Skin.kraft
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                }
                MouseArea {
                    anchors.fill: parent
                    enabled: nameInput.text.trim().length > 0
                    onClicked: sheet.commit()
                }
            }
        }
    }

    background: Rectangle {
        color: Skin.kraft
        radius: 8
        border.color: Skin.rule
        border.width: 1
    }
}
