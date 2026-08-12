import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner

Item {
    id: today
    signal requestLeaveBy()

    // Word-budget strings (at rest): counted by verify-ui
    // words: PONTA DELGADA Day Leave by Med due (titles/chips) + occasion names/times are content numerals

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: width
        contentHeight: column.implicitHeight + 32
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: column
            width: flick.width
            spacing: 16

            // Hero 3:2
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.round(width * 2 / 3)
                Layout.maximumHeight: 360

                Rectangle {
                    anchors.fill: parent
                    color: Theme.groundRule
                }

                Image {
                    anchors.fill: parent
                    source: "qrc:/qt/qml/TripPlanner/assets/placeholders/hero_day6.png"
                    fillMode: Image.PreserveAspectCrop
                }

                Column {
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.margins: 20
                    spacing: 4

                    Text {
                        text: todayVm.portTitle
                        color: "#F7F2E7"
                        font.family: Theme.titleFont()
                        font.pixelSize: 28
                        font.weight: Font.DemiBold
                        style: Text.Outline
                        styleColor: "#14202C"
                    }
                    Row {
                        spacing: 16
                        Text {
                            text: "Day " + todayVm.dayNumber
                            color: "#F7F2E7"
                            font.family: Theme.fontSans
                            font.pixelSize: 16
                        }
                        Text {
                            text: todayVm.weather
                            color: "#F7F2E7"
                            font.family: Theme.fontSans
                            font.pixelSize: 16
                        }
                    }
                }
            }

            // Skin swatch stub (PR2 fills)
            Row {
                Layout.alignment: Qt.AlignHCenter
                spacing: 8
                Text {
                    text: Theme.skinName
                    color: Theme.textSecondary
                    font.family: Theme.fontSans
                    font.pixelSize: 12
                    anchors.verticalCenter: parent.verticalCenter
                }
                Rectangle {
                    width: 28; height: 28; radius: 14
                    color: Theme.ground
                    border.color: Theme.accent
                    border.width: 2
                }
            }

            BridgePanel {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: Math.min(parent.width - 48, 420)
                leaveBy: todayVm.leaveBy
                slackLabel: todayVm.slackLabel
                slackMinutes: todayVm.slackMinutes
                onActivated: today.requestLeaveBy()
            }

            // Occasion rail
            ListView {
                id: rail
                Layout.fillWidth: true
                Layout.preferredHeight: 200
                orientation: ListView.Horizontal
                spacing: 12
                clip: true
                leftMargin: 24
                rightMargin: 24
                model: todayVm.occasions
                delegate: OccasionCard {
                    timeText: modelData.time
                    nameText: modelData.name
                    outfitText: modelData.outfit
                    imageName: modelData.image
                    onTapped: todayVm.occasionTapped(index)
                }
            }

            // Med chip
            Rectangle {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredHeight: Theme.targetMin
                Layout.preferredWidth: medRow.implicitWidth + 28
                radius: height / 2
                color: Theme.groundCard
                border.color: Theme.ornament ? Theme.groundRule : Theme.textPrimary
                border.width: 1
                Row {
                    id: medRow
                    anchors.centerIn: parent
                    spacing: 8
                    Text {
                        text: "Med"
                        color: Theme.textPrimary
                        font.family: Theme.fontSans
                        font.pixelSize: Theme.bodySize
                        font.weight: Font.Medium
                    }
                    Text {
                        text: todayVm.medDueCount + " due"
                        color: Theme.textSecondary
                        font.family: Theme.fontSans
                        font.pixelSize: Theme.bodySize
                    }
                }
            }

            // Capture pair hidden on Windows (K16)
            Item {
                visible: todayVm.captureVisible
                Layout.preferredHeight: 1
                Layout.fillWidth: true
            }

            Item { Layout.preferredHeight: 24; Layout.fillWidth: true }
        }
    }
}
