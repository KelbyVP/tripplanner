import QtQuick
import QtQuick.Layouts
import TripPlanner

Rectangle {
    id: panel
    property string leaveBy: "14:35"
    property string slackLabel: "2h 41m"
    property int slackMinutes: 161
    signal activated()

    height: 96
    radius: Theme.radiusCard
    color: Theme.bridgeGround
    border.color: Theme.ornament ? Theme.bridgeAccent : "transparent"
    border.width: Theme.ornament ? 1 : 0

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "LEAVE BY"
                color: Theme.bridgeText
                font.family: Theme.fontSans
                font.pixelSize: 12
                font.weight: Font.Medium
                Layout.alignment: Qt.AlignVCenter
            }
            Item { Layout.fillWidth: true }
            Text {
                text: panel.leaveBy
                color: Theme.bridgeText
                font.family: Theme.titleFont()
                font.pixelSize: 32
                font.weight: Font.DemiBold
                font.preferShaping: true
            }
        }

        RowLayout {
            Layout.fillWidth: true
            SlackBar {
                Layout.fillWidth: true
                Layout.preferredHeight: 10
                slackMinutes: panel.slackMinutes
            }
            Text {
                text: panel.slackLabel
                color: Theme.bridgeText
                font.family: Theme.fontSans
                font.pixelSize: 14
            }
        }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: panel.activated()
    }
}
