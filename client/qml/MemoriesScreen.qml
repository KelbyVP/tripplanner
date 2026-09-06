pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

// Local captures. Every string arrives finished from Memories.
Item {
    id: screen
    objectName: "memoriesScreen"
    readonly property bool showingEmpty: !Memories.hasItems && !Memories.trashOpen

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    JournalGrain {
        anchors.fill: parent
    }

    Text {
        objectName: "memoriesEmpty"
        anchors.centerIn: parent
        width: parent.width - 48
        horizontalAlignment: Text.AlignHCenter
        visible: screen.showingEmpty
        text: Memories.emptyLine
        color: Skin.muted
        font.family: Skin.fontSans
        font.pixelSize: Theme.sp(14)
    }

    Text {
        objectName: "memoriesEnroll"
        anchors.left: parent.left
        anchors.leftMargin: Theme.pageInset
        y: 8
        z: 1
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

    Column {
        anchors.fill: parent
        anchors.leftMargin: Theme.pageInset
        anchors.rightMargin: Theme.pageInset
        anchors.topMargin: 32
        visible: Memories.hasItems || Memories.trashOpen || Memories.trashLabel.length > 0
        spacing: 8

        Text {
            objectName: "memoriesTrashLabel"
            width: parent.width
            text: Memories.trashLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            visible: Memories.trashLabel.length > 0
            MouseArea {
                objectName: "memoriesTrashTap"
                anchors.fill: parent
                onClicked: Memories.trashOpen ? Memories.closeTrash() : Memories.openTrash()
            }
        }

        Text {
            objectName: "memoriesPickerFallback"
            width: parent.width
            text: Memories.pickerFallbackLine
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            visible: Memories.pickerFallbackLine.length > 0
        }

        ListView {
            id: list
            objectName: "memoriesList"
            width: parent.width
            height: parent.height - y
            clip: true
            model: Memories.trashOpen ? Memories.trashItems : Memories.items
            boundsBehavior: Flickable.StopAtBounds

            delegate: Item {
                id: row
                required property string id
                required property string kindLabel
                required property string caption
                required property string poster
                required property string dayDate
                required property bool isHeader
                required property string durationLine
                required property string trashLeaveLine

                width: list.width
                height: row.isHeader ? 28 : Theme.diaryRowHeight

                Text {
                    visible: row.isHeader
                    text: row.dayDate
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                }

                Text {
                    visible: !row.isHeader
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width
                    text: row.trashLeaveLine.length > 0 ? row.trashLeaveLine : row.caption
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(16)
                    elide: Text.ElideRight
                }

                MouseArea {
                    anchors.fill: parent
                    enabled: !row.isHeader
                    onClicked: Memories.select(row.id)
                }

                Text {
                    objectName: "memoriesRestore"
                    visible: Memories.trashOpen && !row.isHeader
                    z: 1
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    text: Memories.restoreLabel
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    MouseArea {
                        objectName: "memoriesRestoreTap"
                        anchors.fill: parent
                        onClicked: {
                            Memories.select(row.id)
                            Memories.restoreSelected()
                        }
                    }
                }
            }
        }
    }
}
