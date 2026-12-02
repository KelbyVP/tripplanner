pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories

Text {
    objectName: "memoriesEnroll"
    visible: false
    text: Memories.enrollLabel
    color: Skin.ink
    font.family: Skin.fontSans
    font.pixelSize: Theme.sp(14)
    MouseArea {
        objectName: "memoriesEnrollTap"
        anchors.fill: parent
        anchors.margins: -8
        onClicked: Memories.openSearch()
    }
}
