pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import TripPlanner.Skin

// Brief 23 PR 2. The port emergency drawer (app-spec 2.5): a modal bottom
// sheet over the Skin.scrim, the 56 dp penRed emergency call, the port
// agent with its copy rows, the category pill bar, and the phrase cards.
// Every word is a bind to the EmergencyPort view model - the sheet paints
// no text literals. The entry points that open it belong to TP-3; nothing
// here opens itself.
Drawer {
    id: sheet
    objectName: "portEmergencySheet"
    edge: Qt.BottomEdge
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    width: Overlay.overlay ? Overlay.overlay.width : 400
    height: Overlay.overlay ? Overlay.overlay.height * 0.85 : 595

    Overlay.modal: Rectangle {
        color: Skin.scrim
    }

    background: Rectangle {
        color: Skin.card
        radius: 4
    }

    contentItem: Item {
        Flickable {
            anchors.fill: parent
            contentWidth: width
            contentHeight: sheetCol.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            Column {
                id: sheetCol
                width: parent.width
                spacing: 12

                Text {
                    objectName: "emergencyTitle"
                    text: EmergencyPort.portName
                    color: Skin.ink
                    font.family: Skin.fontSerif
                    font.pixelSize: Theme.sp(20)
                    font.weight: Font.Bold
                }

                Text {
                    objectName: "emergencyCountry"
                    text: EmergencyPort.countryName
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                // K5/K9. The one primary action: 56 dp tall, penRed, dialing
                // the local national number. Absent when the port has none.
                Rectangle {
                    objectName: "emergencyCallButton"
                    width: parent.width
                    height: 56
                    radius: 4
                    color: Skin.penRed
                    visible: EmergencyPort.callLabel.length > 0

                    Text {
                        anchors.centerIn: parent
                        text: EmergencyPort.callLabel
                        color: Skin.frame
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(16)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: EmergencyPort.dialNumber(EmergencyPort.localEmergencyNumber)
                    }
                }

                Text {
                    objectName: "emergencyAgency"
                    text: EmergencyPort.agencyName
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(15)
                    font.weight: Font.DemiBold
                }

                // K7. Copy affordances: tapping the row puts it on the
                // clipboard and the toast flashes for 800 ms.
                Item {
                    objectName: "emergencyPhoneCopy"
                    width: parent.width
                    height: 48

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: EmergencyPort.phone
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(15)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: EmergencyPort.copyNumber(EmergencyPort.phone)
                    }
                }

                Item {
                    objectName: "emergencyAddressCopy"
                    width: parent.width
                    height: 48

                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: EmergencyPort.address
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(15)
                        width: parent.width
                        elide: Text.ElideRight
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: EmergencyPort.copyAddress()
                    }
                }

                Row {
                    objectName: "emergencyPills"
                    spacing: 8

                    Repeater {
                        model: EmergencyPort.categories

                        Rectangle {
                            id: pill
                            required property var modelData
                            objectName: "emergencyPill" + pill.modelData
                            width: pillLabel.implicitWidth + 24
                            height: 32
                            radius: 16
                            color: pill.modelData === EmergencyPort.selectedCategoryLabel
                                   ? Skin.tabChoiceOn : Skin.tabChoiceOff

                            Text {
                                id: pillLabel
                                objectName: "emergencyPillLabel"
                                anchors.centerIn: parent
                                text: pill.modelData
                                color: pill.modelData === EmergencyPort.selectedCategoryLabel
                                       ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                                font.weight: Font.DemiBold
                            }

                            MouseArea {
                                anchors.fill: parent
                                anchors.margins: -8
                                onClicked: EmergencyPort.selectCategory(pill.modelData)
                            }
                        }
                    }
                }

                Repeater {
                    model: EmergencyPort.phrases
                    delegate: PhraseCardDelegate { }
                }
            }
        }

        Text {
            objectName: "emergencyCopyToast"
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 24
            visible: copyToastTimer.running
            text: EmergencyPort.copyToast
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            font.weight: Font.DemiBold
        }

        Timer {
            id: copyToastTimer
            interval: 800
        }

        Connections {
            target: EmergencyPort
            function onNumberCopied() { copyToastTimer.restart() }
            function onAddressCopied() { copyToastTimer.restart() }
        }
    }
}
