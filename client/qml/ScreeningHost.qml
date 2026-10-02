pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Screening

ScreeningScreen {
    id: root
    property string day: ""

    Component.onCompleted: {
        if (root.day === "")
            Screening.screenAll()
        else
            Screening.screenDay(root.day)
    }

    Component.onDestruction: Screening.clear()
}
