import QtQuick
import QtQuick.Layouts
import TripPlanner

Item {
    id: stub
    property string stubId: "ports"

    readonly property var copy: ({
        "ports": { title: "Ports", line: "Port days arrive in a later slice." },
        "pack": { title: "Pack", line: "Packing list arrives in Brief 07." },
        "memories": { title: "Memories", line: "Captures arrive in a later slice." }
    })

    Rectangle {
        anchors.fill: parent
        color: Theme.jillGround
    }

    Column {
        anchors.centerIn: parent
        width: parent.width - 48
        spacing: 10
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: (stub.copy[stub.stubId] || stub.copy.ports).title
            color: Theme.jillInk
            font.family: Theme.fontSans
            font.pixelSize: 22
            font.weight: Font.Bold
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: (stub.copy[stub.stubId] || stub.copy.ports).line
            color: Theme.jillMuted
            font.family: Theme.fontSans
            font.pixelSize: 14
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: todayVm.fixtureBanner
            color: Theme.jillMuted2
            font.family: Theme.fontSans
            font.pixelSize: 11
        }
    }
}
