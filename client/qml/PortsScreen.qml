pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

// Land-day list. Every string arrives finished from Ports.
Item {
    id: screen
    objectName: "portsScreen"
    readonly property bool showingEmpty: Ports.isEmpty
    // Brief 23 PR 3. Test seam: the drawer is a Popup, not an Item child,
    // so the harness reaches it through this alias instead of children.
    readonly property alias emergencySheet: portEmergencySheet

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    JournalGrain {
        anchors.fill: parent
    }

    Text {
        objectName: "portsEmpty"
        anchors.centerIn: parent
        width: parent.width - 48
        horizontalAlignment: Text.AlignHCenter
        visible: screen.showingEmpty
        text: Ports.emptyLine
        color: Skin.muted
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
    }

    ListView {
        id: list
        objectName: "portsList"
        anchors.fill: parent
        anchors.leftMargin: Theme.pageInset
        anchors.rightMargin: Theme.pageInset
        visible: !screen.showingEmpty
        clip: true
        model: Ports.ports
        boundsBehavior: Flickable.StopAtBounds

        delegate: Item {
            id: row
            required property int index
            required property string name
            required property string dateLine
            required property string window
            required property bool isLive

            width: list.width
            height: row.window.length > 0 ? Theme.diaryCriticalRowHeight
                                          : Theme.diaryRowHeight

            Rectangle {
                visible: row.isLive
                width: 3
                height: parent.height
                color: Skin.rule
            }

            Column {
                anchors.verticalCenter: parent.verticalCenter
                x: row.isLive ? 12 : 0
                width: parent.width - x
                spacing: 2

                Text {
                    width: parent.width
                    text: row.name
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(16)
                    elide: Text.ElideRight
                }
                Text {
                    width: parent.width
                    text: row.dateLine
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                }
                Text {
                    width: parent.width
                    visible: row.window.length > 0
                    text: row.window
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                }
            }

            // Brief 23 K3. The row cue narrows by the trailing 56 dp, so a
            // tap there never walks the traveler to Today out from under the
            // sheet (Brief 16 K15 holds for the rest of the row).
            MouseArea {
                anchors.fill: parent
                anchors.rightMargin: 56
                onClicked: Ports.activateRow(row.index)
            }

            // Brief 23 K3/K9. The emergency affordance in the trailing 56 dp:
            // a drawn penRed cross, z 2 above the row cue. Icon-only - the
            // sheet carries the words - so nothing is painted here.
            Item {
                id: emergencyButton
                objectName: "portsEmergencyButton"
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                width: 56
                z: 2

                Rectangle {
                    width: 4
                    height: 18
                    radius: 2
                    color: Skin.penRed
                    anchors.centerIn: parent
                }
                Rectangle {
                    width: 18
                    height: 4
                    radius: 2
                    color: Skin.penRed
                    anchors.centerIn: parent
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        EmergencyPort.selectPort(row.name)
                        portEmergencySheet.open()
                    }
                }
            }
        }
    }

    PortEmergencySheet {
        id: portEmergencySheet
    }
}
