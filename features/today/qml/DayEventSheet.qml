pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Today

// TP-15. Traveler day event — no placeholders in the diary; sheet only on demand.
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

    function openNew() {
        timeInput.text = ""
        nameInput.text = ""
        noteInput.text = ""
        sheet.open()
    }

    contentItem: ColumnLayout {
        spacing: Theme.sp(10)

        Text {
            text: Today.addEventLabel
            color: Skin.ink
            font.family: Skin.fontSerif
            font.pixelSize: Theme.sp(20)
            font.weight: Font.Bold
        }

        TextField {
            id: timeInput
            objectName: "dayEventTime"
            Layout.fillWidth: true
            placeholderText: Today.eventTimePlaceholder
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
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
                    onClicked: {
                        Today.addEvent(timeInput.text, nameInput.text, noteInput.text)
                        sheet.close()
                    }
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
