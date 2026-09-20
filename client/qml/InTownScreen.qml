import QtQuick
import TripPlanner.Skin
import TripPlanner.InTown

Rectangle {
    id: root
    color: Skin.canvas

    signal backRequested()

    Column {
        anchors.centerIn: parent
        spacing: Theme.sp(12)
        visible: InTown.isEmpty

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: InTown.emptyLine
            font.pixelSize: Theme.sp(16)
            font.family: Skin.fontSans
            color: Skin.muted
        }
    }
}
