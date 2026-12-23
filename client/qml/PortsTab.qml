pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Plan
import TripPlanner.Ports

Item {
    id: root
    objectName: "portsTab"
    property var shell
    property string activeSubTab: "ports"

    signal dateChosen(string date)

    function refresh() {
        Ports.refresh()
        Plan.refreshModules()
    }

    Component.onCompleted: root.refresh()

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(46, Math.ceil(Theme.sp(40)))

            Row {
                anchors.centerIn: parent
                spacing: Theme.sp(6)

                Rectangle {
                    objectName: "planSubTabPorts"
                    width: portsPillLabel.implicitWidth + 20
                    height: Math.max(32, Math.ceil(Theme.sp(28)))
                    radius: 16
                    color: root.activeSubTab === "ports" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: portsPillLabel
                        anchors.centerIn: parent
                        text: Plan.subTabPortsLabel
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: root.activeSubTab === "ports"
                        color: root.activeSubTab === "ports" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.activeSubTab = "ports"
                    }
                }

                Rectangle {
                    objectName: "planSubTabGroup"
                    width: groupPillLabel.implicitWidth + 20
                    height: Math.max(32, Math.ceil(Theme.sp(28)))
                    radius: 16
                    color: root.activeSubTab === "group" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: groupPillLabel
                        anchors.centerIn: parent
                        text: Plan.subTabGroupLabel
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: root.activeSubTab === "group"
                        color: root.activeSubTab === "group" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.activeSubTab = "group"
                    }
                }

                Rectangle {
                    objectName: "planSubTabFlights"
                    width: flightsPillLabel.implicitWidth + 20
                    height: Math.max(32, Math.ceil(Theme.sp(28)))
                    radius: 16
                    color: root.activeSubTab === "flights" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: flightsPillLabel
                        anchors.centerIn: parent
                        text: Plan.subTabFlightsLabel
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: root.activeSubTab === "flights"
                        color: root.activeSubTab === "flights" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.activeSubTab = "flights"
                    }
                }

                Rectangle {
                    objectName: "planSubTabCabins"
                    width: cabinsPillLabel.implicitWidth + 20
                    height: Math.max(32, Math.ceil(Theme.sp(28)))
                    radius: 16
                    color: root.activeSubTab === "cabins" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: cabinsPillLabel
                        anchors.centerIn: parent
                        text: Plan.subTabCabinsLabel
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: root.activeSubTab === "cabins"
                        color: root.activeSubTab === "cabins" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.activeSubTab = "cabins"
                    }
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            PlanScreen {
                id: planScreen
                anchors.fill: parent
                visible: root.activeSubTab === "ports"
            }

            GroupCoordinationView {
                id: groupView
                anchors.fill: parent
                visible: root.activeSubTab === "group"
            }

            FlightSandboxView {
                id: flightsView
                anchors.fill: parent
                visible: root.activeSubTab === "flights"
            }

            CabinScorerView {
                id: cabinsView
                anchors.fill: parent
                visible: root.activeSubTab === "cabins"
            }
        }
    }

    Connections {
        target: Ports
        function onRowActivated(date) {
            if (!root.shell)
                return
            root.shell.selectTab("today")
            root.dateChosen(date)
        }
        function onInTownRequested(portName, country, allAboardMin, gangwayOpenMin) {
            if (!root.shell || !root.shell.openInTownForPlace)
                return
            root.shell.openInTownForPlace(portName, country, allAboardMin, gangwayOpenMin)
        }
    }
}
