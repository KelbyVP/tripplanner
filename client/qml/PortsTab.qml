pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Plan
import TripPlanner.Ports
import TripPlanner.Today

PlanScreen {
    id: root
    property var shell

    function refresh() {
        Ports.refresh()
    }

    Component.onCompleted: root.refresh()

    Connections {
        target: Ports
        function onRowActivated(date) {
            if (!root.shell)
                return
            root.shell.destination = "today"
            Today.selectDate(date)
        }
    }
}
