pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories

Item {
    id: tray
    objectName: "reviewTray"

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
        MouseArea {
            anchors.fill: parent
            onClicked: Memories.closeTray()
        }
    }

    ListView {
        id: list
        objectName: "reviewTrayList"
        anchors.fill: parent
        anchors.margins: Theme.pageInset
        clip: true
        model: Memories.tray
        boundsBehavior: Flickable.StopAtBounds

        delegate: Item {
            id: row
            required property string id
            required property string dayDate
            required property bool isHeader
            required property bool preselected
            required property string groupId
            required property string groupExtraLine
            required property bool needsDay
            required property string confidenceWord
            required property string reasonLine
            required property var dayChips
            required property var plainDays

            width: list.width
            height: row.isHeader ? 64 : Theme.diaryRowHeight

            Column {
                visible: row.isHeader
                width: parent.width
                spacing: 4
                Text {
                    text: row.dayDate
                    color: Skin.ink
                    font.pixelSize: Theme.sp(14)
                }
                Text {
                    visible: !row.needsDay
                    text: Memories.approveDayLabel
                    color: Skin.ink
                    font.pixelSize: Theme.sp(14)
                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.approveDay(row.dayDate)
                    }
                }
                Text {
                    visible: !row.needsDay
                    text: Memories.shareDayLabel
                    color: Skin.muted
                    font.pixelSize: Theme.sp(14)
                    opacity: Memories.shareDayEnabled ? 1 : 0.4
                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.shareDay(row.dayDate)
                    }
                }
                Text {
                    visible: !row.needsDay && !Memories.shareDayEnabled
                    text: Memories.shareDayBlockedLine
                    color: Skin.muted
                    font.pixelSize: Theme.sp(12)
                }
                Text {
                    objectName: "chooseDayControl"
                    visible: row.needsDay
                    text: Memories.chooseDayLabel
                    color: Skin.ink
                    font.pixelSize: Theme.sp(14)
                    MouseArea {
                        objectName: "chooseDayTap"
                        anchors.fill: parent
                        onClicked: Memories.chooseDay(row.id, row.dayDate)
                    }
                }
            }

            Row {
                visible: !row.isHeader
                anchors.verticalCenter: parent.verticalCenter
                spacing: 8
                Text {
                    text: row.confidenceWord
                    color: Skin.ink
                    font.pixelSize: Theme.sp(14)
                }
                Text {
                    text: row.reasonLine
                    color: Skin.muted
                    font.pixelSize: Theme.sp(12)
                }
                Repeater {
                    model: row.needsDay
                           ? (row.dayChips.length > 0 ? row.dayChips : row.plainDays)
                           : []
                    delegate: Text {
                        required property string modelData
                        text: modelData
                        color: Skin.ink
                        font.pixelSize: Theme.sp(12)
                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.chooseDay(row.id, modelData)
                        }
                    }
                }
                Text {
                    text: row.groupExtraLine
                    color: Skin.ink
                    font.pixelSize: Theme.sp(14)
                    visible: row.groupExtraLine.length > 0
                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.expandGroup(row.groupId)
                    }
                }
                Text {
                    text: Memories.useForNextLabel
                    color: Skin.ink
                    font.pixelSize: Theme.sp(12)
                    visible: row.needsDay
                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.useForNext(row.id, row.dayDate)
                    }
                }
                MouseArea {
                    objectName: "preselectToggle"
                    width: 24
                    height: 24
                    onClicked: Memories.togglePreselect(row.id)
                    Rectangle {
                        anchors.fill: parent
                        border.color: Skin.ink
                        border.width: 1
                        color: Skin.kraft
                        radius: 2
                    }
                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: 5
                        color: Skin.ink
                        visible: row.preselected
                    }
                }
            }
        }
    }
}
