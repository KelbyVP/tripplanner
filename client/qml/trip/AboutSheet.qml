pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import TripPlanner.Skin

// Settings / About: brand, installed version, live 5-skin switcher, and entry
// to the §2.7 skin-category Theme map screen. Opened from the persistent frame.
Rectangle {
    id: root
    objectName: "aboutSheet"
    color: Skin.frameGround

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        preventStealing: true
        onClicked: TripGate.closeAbout()
    }

    Rectangle {
        width: Math.min(parent.width - Theme.pageInset * 2, Theme.dialogMaxWidth)
        height: contentCol.implicitHeight + Theme.sp(36)
        anchors.centerIn: parent
        radius: 8
        color: Skin.card
        border.color: Skin.rule
        border.width: 1

        MouseArea {
            anchors.fill: parent
        }

        ColumnLayout {
            id: contentCol
            anchors.fill: parent
            anchors.margins: Theme.sp(18)
            spacing: Theme.sp(12)

            Text {
                text: TripGate.aboutTitle
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                color: Skin.muted
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
            }

            Text {
                text: TripGate.brandLine
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(28)
                font.weight: Font.Bold
                color: Skin.ink
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
            }

            Text {
                objectName: "aboutVersion"
                text: TripGate.versionLine
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(15)
                color: Skin.muted
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
            }

            Flow {
                objectName: "aboutSkinChoices"
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignHCenter
                spacing: Theme.sp(8)

                Repeater {
                    model: Settings.skinChoices

                    delegate: Rectangle {
                        id: skinChip
                        required property var modelData
                        objectName: "aboutSkinChip-" + skinChip.modelData.id
                        width: skinLabel.implicitWidth + 20
                        height: Theme.sp(32)
                        radius: 4
                        color: Skin.skinId === skinChip.modelData.id
                               ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: skinLabel
                            anchors.centerIn: parent
                            text: skinChip.modelData.name
                            color: Skin.skinId === skinChip.modelData.id
                                   ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            font.weight: Font.DemiBold
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: Skin.setSkin(skinChip.modelData.id)
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Theme.sp(4)
                spacing: Theme.sp(10)

                Rectangle {
                    objectName: "aboutThemeSettings"
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.sp(40)
                    radius: 4
                    color: Skin.card
                    border.color: Skin.navy
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: TripGate.themeSettingsLabel
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            TripGate.closeAbout()
                            NavigationState.openOverlay("settings")
                        }
                    }
                }

                Rectangle {
                    objectName: "aboutClose"
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.sp(40)
                    radius: 4
                    color: Skin.navy

                    Text {
                        anchors.centerIn: parent
                        text: TripGate.cancelLabel
                        color: Skin.kraft
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: TripGate.closeAbout()
                    }
                }
            }
        }
    }
}
