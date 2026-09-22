pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin

// TP-13. Kind first (vocabulary pack), then name and dates.
Rectangle {
    id: root
    objectName: "tripCreateSheet"
    color: Skin.frameGround

    property string chosenKind: "cruise"

    MouseArea {
        anchors.fill: parent
        onClicked: TripGate.closeSheets()
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Math.min(parent.height * 0.85, form.implicitHeight + Theme.sp(48))
        color: Skin.kraft
        radius: 12

        MouseArea { anchors.fill: parent }

        ColumnLayout {
            id: form
            anchors.fill: parent
            anchors.margins: Theme.pageInset
            spacing: Theme.sp(12)

            Text {
                text: TripGate.newTripTitle
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(22)
                color: Skin.ink
                Layout.fillWidth: true
            }

            Flow {
                Layout.fillWidth: true
                spacing: Theme.sp(8)
                Repeater {
                    model: TripGate.kindOptions
                    delegate: Rectangle {
                        required property var modelData
                        width: Theme.sp(96)
                        height: Theme.sp(40)
                        radius: 4
                        color: root.chosenKind === modelData.kind ? Skin.actionButtonOn : Skin.captureButton
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.centerIn: parent
                            text: modelData.label
                            color: root.chosenKind === modelData.kind ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(13)
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.chosenKind = modelData.kind
                        }
                    }
                }
            }

            TextField {
                id: nameField
                objectName: "tripCreateName"
                Layout.fillWidth: true
                placeholderText: TripGate.namePlaceholder
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(15)
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.sp(8)

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.sp(44)
                    radius: 4
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: TripGate.cancelLabel
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(15)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: TripGate.closeSheets()
                    }
                }

                Rectangle {
                    objectName: "tripCreateSave"
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.sp(44)
                    radius: 4
                    color: Skin.navy
                    opacity: nameField.text.trim().length > 0 ? 1.0 : 0.45

                    Text {
                        anchors.centerIn: parent
                        text: TripGate.saveLabel
                        color: Skin.kraft
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(15)
                    }

                    MouseArea {
                        anchors.fill: parent
                        enabled: nameField.text.trim().length > 0
                        onClicked: {
                            TripGate.createTrip(nameField.text, root.chosenKind, "", "")
                        }
                    }
                }
            }
        }
    }
}
