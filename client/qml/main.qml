import QtQuick
import QtQuick.Window
import TripPlanner

Window {
    id: root
    width: 480
    height: 820
    visible: true
    title: "TripPlanner - Jill look (" + Theme.skinName + ")"
    color: Theme.jillDesktopWash

    AppFrame {
        anchors.fill: parent
    }

    Shortcut {
        sequence: "Ctrl+T"
        onActivated: skinController.cycle()
    }
}
