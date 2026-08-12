import QtQuick
import QtQuick.Window
import TripPlanner

Window {
    id: root
    width: 1100
    height: 720
    visible: true
    title: "TripPlanner — Brief 06 look lock (" + Theme.skinName + ")"
    color: Theme.ground

    AppFrame {
        anchors.fill: parent
    }

    Shortcut {
        sequence: "Ctrl+T"
        onActivated: skinController.cycle()
    }
}
