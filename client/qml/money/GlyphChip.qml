pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

Rectangle {
    id: chip
    property string glyph: ""
    property string label: ""
    property string whyText: ""
    signal clicked()

    implicitWidth: chipRow.implicitWidth + 16
    implicitHeight: 28
    radius: 4
    color: Skin.card
    border.color: Skin.rule
    border.width: 1

    Row {
        id: chipRow
        anchors.centerIn: parent
        spacing: 4

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: chip.glyph
            font.pixelSize: Theme.sp(12)
            color: Skin.ink
        }

        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: chip.label
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(11)
            color: Skin.ink
        }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: chip.clicked()
    }
}
