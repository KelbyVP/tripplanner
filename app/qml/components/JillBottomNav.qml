pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Memories

// The icons are drawn from Rectangle primitives, not written as glyphs, so no
// destination can ever fall back to a tofu box on a device that lacks a symbol.
Rectangle {
    id: nav
    property string activeTab: "today"
    property bool dark: false
    signal tabClicked(string tab)

    color: nav.dark ? Skin.navGroundDark : Skin.navGround
    border.color: nav.dark ? Skin.navEdgeDark : Skin.navEdge
    border.width: 1

    RowLayout {
        anchors.fill: parent
        anchors.bottomMargin: 4
        spacing: 0

        Repeater {
            model: Destinations.tabs

            delegate: Item {
                id: tab
                required property var modelData

                Layout.fillWidth: true
                Layout.fillHeight: true

                readonly property bool selected: tab.modelData.id === nav.activeTab
                // Four palette states, read as properties. This was
                // Skin.tabInk(tab.selected, nav.dark) - a function call, so the
                // binding depended on nothing that skinChanged notifies and the
                // bar stopped repainting on Ctrl+T.
                readonly property color tabColor: tab.selected
                    ? (nav.dark ? Skin.navSelectedDark : Skin.navSelected)
                    : (nav.dark ? Skin.navUnselectedDark : Skin.navUnselected)

                Column {
                    // Named so the width matrix can assert the bar makes room
                    // for the type it carries at 200 percent (app-spec 2.3).
                    objectName: "tabColumn"
                    anchors.centerIn: parent
                    spacing: 3

                    NavIcon {
                        dest: tab.modelData.id
                        ink: tab.tabColor
                        anchors.horizontalCenter: parent.horizontalCenter
                    }

                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: tab.modelData.label
                        color: tab.tabColor
                        font.pixelSize: Theme.sp(12)
                        font.family: Skin.fontSerif
                        font.weight: tab.selected ? Font.Bold : Font.Normal
                    }

                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: Memories.pendingBadge
                        visible: tab.modelData.id === "memories" && Memories.pendingBadge.length > 0
                        color: tab.tabColor
                        font.pixelSize: Theme.sp(10)
                        font.family: Skin.fontSans
                    }
                }
                MouseArea {
                    objectName: "tabHit-" + tab.modelData.id
                    anchors.fill: parent
                    onClicked: nav.tabClicked(tab.modelData.id)
                }
            }
        }
    }
}
