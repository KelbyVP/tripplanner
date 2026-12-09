pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

// Land-day list. Every string arrives finished from Ports.
Item {
    id: screen
    objectName: "portsScreen"
    readonly property bool showingEmpty: Ports.isEmpty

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
        width: Math.min(parent.width, Theme.contentMaxWidth) - 48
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
        width: Math.min(parent.width, Theme.contentMaxWidth) - 2 * Theme.pageInset
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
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
                width: parent.width - x - inTownAction.width - emergencyAction.width - 16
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

            MouseArea {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.right: inTownAction.left
                onClicked: Ports.activateRow(row.index)
            }

            Item {
                id: inTownAction
                objectName: "portInTownAction"
                anchors.right: emergencyAction.left
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                width: 56
                height: 48
                z: 2

                Text {
                    anchors.fill: parent
                    horizontalAlignment: Text.AlignRight
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                    text: Ports.inTownLabel
                    color: Skin.navy
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    font.weight: Font.DemiBold
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: Ports.openInTownRow(row.index)
                }
            }

            Item {
                id: emergencyAction
                objectName: "portEmergencyAction"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: 68
                height: 48
                z: 2

                Text {
                    anchors.fill: parent
                    horizontalAlignment: Text.AlignRight
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                    text: Ports.emergencyLabel
                    color: Skin.penRed
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        PortEmergency.selectPort(row.name)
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
