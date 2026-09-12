pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Pack

Item {
    id: root

    property string activeSubTab: "pack"
    readonly property bool showingEmpty: Pack.isEmpty
    readonly property string emptyLine: Pack.emptyLine

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Persistent Top Segmented Switch: [ Pack ] · [ Readiness ]
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 48

            Row {
                anchors.centerIn: parent
                spacing: 8

                Rectangle {
                    id: packTabBtn
                    width: 110
                    height: 32
                    radius: 16
                    color: root.activeSubTab === "pack" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: "Pack"
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.bold: root.activeSubTab === "pack"
                        color: root.activeSubTab === "pack" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.activeSubTab = "pack"
                    }
                }

                Rectangle {
                    id: readinessTabBtn
                    width: 110
                    height: 32
                    radius: 16
                    color: root.activeSubTab === "readiness" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: "Readiness"
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.bold: root.activeSubTab === "readiness"
                        color: root.activeSubTab === "readiness" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.activeSubTab = "readiness"
                    }
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            PackScreen {
                id: packScreen
                anchors.fill: parent
                visible: root.activeSubTab === "pack"
            }

            // Readiness Container (housing entry requirements and luggage in PR 3-5)
            Item {
                id: readinessContainer
                anchors.fill: parent
                visible: root.activeSubTab === "readiness"

                Rectangle {
                    anchors.centerIn: parent
                    width: Math.min(parent.width - 32, 400)
                    height: 100
                    radius: 8
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: "Readiness"
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        color: Skin.muted
                    }
                }
            }
        }
    }
}
