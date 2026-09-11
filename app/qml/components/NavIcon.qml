pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: icon
    required property string dest
    required property color ink

    width: 22
    height: 20

    // Today: the ringed day of a diary.
    Rectangle {
        visible: icon.dest === "today"
        width: 20
        height: 20
        radius: 10
        anchors.centerIn: parent
        color: "transparent"
        border.color: icon.ink
        border.width: 2
    }
    Rectangle {
        visible: icon.dest === "today"
        width: 8
        height: 8
        radius: 4
        anchors.centerIn: parent
        color: icon.ink
    }

    // Ports: the ruled lines of a list.
    Column {
        visible: icon.dest === "ports"
        anchors.centerIn: parent
        spacing: 5
        Repeater {
            model: 3
            delegate: Rectangle {
                width: 20
                height: 2
                color: icon.ink
            }
        }
    }

    // Pack: a case with a handle.
    Rectangle {
        visible: icon.dest === "pack"
        width: 20
        height: 12
        radius: 3
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        color: "transparent"
        border.color: icon.ink
        border.width: 2
    }
    Rectangle {
        visible: icon.dest === "pack"
        width: 8
        height: 2
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 3
        color: icon.ink
    }

    // Memories: a photograph with a lens.
    Rectangle {
        visible: icon.dest === "memories"
        width: 20
        height: 16
        radius: 2
        anchors.centerIn: parent
        color: "transparent"
        border.color: icon.ink
        border.width: 2
    }
    Rectangle {
        visible: icon.dest === "memories"
        width: 7
        height: 7
        radius: 3.5
        anchors.centerIn: parent
        color: "transparent"
        border.color: icon.ink
        border.width: 2
    }

    // Money: a banknote with an inner coin circle (Brief 21 K7).
    Rectangle {
        visible: icon.dest === "money"
        width: 20
        height: 14
        radius: 2
        anchors.centerIn: parent
        color: "transparent"
        border.color: icon.ink
        border.width: 2
    }
    Rectangle {
        visible: icon.dest === "money"
        width: 6
        height: 6
        radius: 3
        anchors.centerIn: parent
        color: "transparent"
        border.color: icon.ink
        border.width: 1
    }
}
