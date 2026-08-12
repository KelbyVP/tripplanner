import QtQuick
import QtQuick.Layouts
import TripPlanner

Rectangle {
    id: nav
    property string activeTab: "today"
    property bool dark: false
    signal tabClicked(string tab)

    color: dark ? "#162a36" : "#ffffff"
    border.color: dark ? "#264653" : Theme.jillNavBorder
    border.width: 1

    RowLayout {
        anchors.fill: parent
        anchors.bottomMargin: 4
        spacing: 0

        Repeater {
            model: [
                { id: "today", icon: "⌂", label: "Today" },
                { id: "ports", icon: "▦", label: "Ports" },
                { id: "pack", icon: "◫", label: "Pack" },
                { id: "memories", icon: "◎", label: "Memories" }
            ]
            delegate: Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                readonly property bool on: modelData.id === nav.activeTab
                readonly property color onColor: dark ? Theme.jillGoldEnd : Theme.jillTeal
                readonly property color offColor: dark ? "#88aabb" : Theme.jillNavMuted

                Column {
                    anchors.centerIn: parent
                    spacing: 2
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: modelData.icon
                        color: on ? onColor : offColor
                        font.pixelSize: 16
                        font.family: Theme.fontSans
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: modelData.label
                        color: on ? onColor : offColor
                        font.pixelSize: 10
                        font.family: Theme.fontSans
                        font.weight: on ? Font.Bold : Font.Normal
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: nav.tabClicked(modelData.id)
                }
            }
        }
    }
}
