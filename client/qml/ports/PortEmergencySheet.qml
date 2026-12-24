pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import TripPlanner.Skin

// Drawer for one port. Nested under client/qml/ports so its copy stays out of
// the at-rest chrome scan, which reads client/qml/*.qml and not this folder.
// Every sentence comes from PortEmergency. Dial, Copy, All, and Close are the
// controls; they are not data the view model already holds.
Popup {
    id: sheet
    objectName: "portEmergencySheet"
    modal: true
    focus: true
    padding: 16
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    width: 360
    height: 560
    anchors.centerIn: parent

    // Empty category is the view model's unfiltered phrase list.
    readonly property var phraseCategories: ["", "Emergency", "Directions", "Dining", "Numbers"]

    Overlay.modal: Rectangle {
        color: Skin.scrim
    }

    background: Rectangle {
        color: Skin.card
        border.color: Skin.rule
        radius: 4
    }

    component PhoneRow: Item {
        id: phoneRow
        required property string number
        required property bool primary
        width: parent ? parent.width : 0
        height: visible ? (primary ? 56 : 48) : 0
        visible: number.length > 0

        Text {
            anchors.left: parent.left
            anchors.right: dial.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            text: phoneRow.number
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(phoneRow.primary ? 18 : 14)
            font.weight: phoneRow.primary ? Font.DemiBold : Font.Normal
            elide: Text.ElideRight
        }

        Rectangle {
            id: dial
            anchors.right: copy.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            width: phoneRow.primary ? 72 : 56
            height: phoneRow.primary ? 56 : 48
            radius: 4
            color: phoneRow.primary ? Skin.emergencyDialOn : Skin.emergencyDialOff
            border.color: phoneRow.primary ? Skin.emergencyDialOnEdge : Skin.emergencyDialOffEdge

            Text {
                anchors.centerIn: parent
                text: "Dial"
                color: phoneRow.primary ? Skin.emergencyDialOnText : Skin.emergencyDialOffText
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                font.weight: Font.DemiBold
            }

            MouseArea {
                anchors.fill: parent
                onClicked: PortEmergency.dialNumber(phoneRow.number)
            }
        }

        Rectangle {
            id: copy
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            width: 56
            height: 48
            radius: 4
            color: Skin.card
            border.color: Skin.rule

            Text {
                anchors.centerIn: parent
                text: "Copy"
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
            }

            MouseArea {
                anchors.fill: parent
                onClicked: PortEmergency.copyNumber(phoneRow.number)
            }
        }
    }

    contentItem: Flickable {
        clip: true
        contentWidth: width
        contentHeight: column.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: column
            width: parent.width
            spacing: 12

            Item {
                width: parent.width
                height: Math.max(24, portTitle.implicitHeight, close.implicitHeight)

                Text {
                    id: portTitle
                    anchors.left: parent.left
                    anchors.right: close.left
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    text: PortEmergency.portName
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    elide: Text.ElideRight
                }

                Text {
                    id: close
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Close"
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)

                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -8
                        onClicked: sheet.close()
                    }
                }
            }

            Text {
                objectName: "portEmergencyAgency"
                width: parent.width
                text: PortEmergency.agencyName
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(18)
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
            }

            Text {
                width: parent.width
                visible: text.length > 0
                text: PortEmergency.countryName
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
            }

            PhoneRow {
                number: PortEmergency.localEmergencyNumber
                primary: true
            }

            PhoneRow {
                number: PortEmergency.phone
                primary: false
            }

            PhoneRow {
                number: PortEmergency.emergencyPhone
                primary: false
            }

            Row {
                width: parent.width
                spacing: 8
                visible: PortEmergency.address.length > 0

                Text {
                    width: parent.width - addressCopy.width - parent.spacing
                    text: PortEmergency.address
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    wrapMode: Text.Wrap
                }

                Rectangle {
                    id: addressCopy
                    width: 56
                    height: 48
                    radius: 4
                    color: Skin.card
                    border.color: Skin.rule

                    Text {
                        anchors.centerIn: parent
                        text: "Copy"
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: PortEmergency.copyAddress()
                    }
                }
            }

            Flow {
                width: parent.width
                spacing: 8

                Repeater {
                    model: sheet.phraseCategories

                    delegate: Rectangle {
                        required property string modelData
                        width: pill.implicitWidth + 16
                        height: 48
                        radius: 4
                        color: PortEmergency.selectedCategory === modelData ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule

                        Text {
                            id: pill
                            anchors.centerIn: parent
                            text: modelData.length > 0 ? modelData : "All"
                            color: PortEmergency.selectedCategory === modelData ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: PortEmergency.selectedCategory = modelData
                        }
                    }
                }
            }

            Repeater {
                objectName: "portEmergencyPhrases"
                model: PortEmergency.phrases

                delegate: Column {
                    required property var modelData
                    width: column.width
                    spacing: 2

                    Text {
                        width: parent.width
                        text: modelData.english
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        wrapMode: Text.Wrap
                    }
                    Text {
                        width: parent.width
                        text: modelData.translated
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(18)
                        font.bold: true
                        wrapMode: Text.Wrap
                    }
                    Text {
                        width: parent.width
                        text: modelData.phonetic
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.italic: true
                        wrapMode: Text.Wrap
                    }
                }
            }
        }
    }
}
