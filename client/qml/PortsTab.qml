pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Plan
import TripPlanner.Ports

PlanScreen {
    id: root
    property var shell

    signal dateChosen(string date)

    function refresh() {
        Ports.refresh()
    }

    Component.onCompleted: root.refresh()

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
