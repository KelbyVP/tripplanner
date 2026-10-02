pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Money

MoneyScreen {
    id: root

    function refresh() {
        Money.refresh()
    }

    Component.onCompleted: root.refresh()
}
