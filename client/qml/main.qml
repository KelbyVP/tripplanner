import QtQuick
import QtQuick.Window
import TripPlanner

Window {
    id: root
    width: 1100
    height: 720
    visible: true
    title: "TripPlanner — Brief 06 look lock"
    color: Theme.ground

    AppFrame {
        anchors.fill: parent
    }
}
