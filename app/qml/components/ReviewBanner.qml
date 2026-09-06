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
        anchors.left: parent.left
        anchors.right: dismiss.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.leftMargin: Theme.pageInset
        text: Memories.bannerLine
        color: Skin.ink
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
        verticalAlignment: Text.AlignVCenter
    }

    MouseArea {
        objectName: "reviewBannerTap"
        anchors.left: parent.left
        anchors.right: dismiss.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        onClicked: {
            Memories.openTray()
            banner.openRequested()
        }
    }

    MouseArea {
        id: dismiss
        objectName: "reviewBannerDismiss"
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: height
        onClicked: Memories.dismissBanner()
    }
}
