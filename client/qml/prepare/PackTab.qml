pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Pack

PrepareScreen {
    id: root

    function refresh() {
        Pack.refresh()
    }

    Component.onCompleted: root.refresh()
}
