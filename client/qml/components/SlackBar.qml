import QtQuick
import TripPlanner

Item {
    id: bar
    property int slackMinutes: 161
    property int dayMinutes: 480
    height: 10

    Rectangle {
        anchors.fill: parent
        radius: 5
        color: Theme.bridgeGround === Theme.ground ? "#DDDDDD" : "#1C3A57"
        opacity: 0.5
    }

    Rectangle {
        height: parent.height
        width: Math.max(8, parent.width * Math.min(1.0, bar.slackMinutes / Math.max(1, bar.dayMinutes)))
        radius: 5
        color: Theme.bridgeAccent !== undefined ? (Theme.skinId === "programme" || Theme.skinId === "deck" ? "#DCC189" : Theme.ok) : Theme.ok
    }
}
