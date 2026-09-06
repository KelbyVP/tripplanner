pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories

Item {
    id: banner
    objectName: "reviewBanner"
    visible: Memories.bannerVisible
    height: visible ? 36 : 0
    signal openRequested()

    Text {
        anchors.fill: parent
        anchors.leftMargin: Theme.pageInset
        anchors.rightMargin: Theme.pageInset
        text: Memories.bannerLine
        color: Skin.ink
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
        verticalAlignment: Text.AlignVCenter
    }

    MouseArea {
        objectName: "reviewBannerTap"
        anchors.fill: parent
        onClicked: {
            Memories.openTray()
            banner.openRequested()
        }
    }
}
