import QtQuick
import TripPlanner

Row {
    id: row
    spacing: 10

    Repeater {
        model: skinController.swatches
        delegate: Item {
            width: 36
            height: 36
            property bool selected: modelData.id === Theme.skinId

            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: modelData.ground
                border.color: selected ? Theme.accent : Theme.textSecondary
                border.width: selected ? 3 : 1
            }

            MouseArea {
                anchors.fill: parent
                onClicked: skinController.setSkin(modelData.id)
            }

            Accessible.name: modelData.name
        }
    }

    Text {
        anchors.verticalCenter: parent.verticalCenter
        text: Theme.skinName
        color: Theme.textSecondary
        font.family: Theme.fontSans
        font.pixelSize: 12
    }
}
