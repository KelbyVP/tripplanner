pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories

Item {
    id: search
    objectName: "personSearch"
    visible: Memories.searchOpen

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
        MouseArea {
            anchors.fill: parent
            onClicked: Memories.closeSearch()
        }
    }

    Column {
        anchors.fill: parent
        anchors.margins: Theme.pageInset
        spacing: 8

        Text {
            text: Memories.scopeLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
        }

        Text {
            text: Memories.enrollLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
        }

        Text {
            text: Memories.enrollPromptLine
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
        }

        Text {
            text: Memories.confirmMatchLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
        }

        Text {
            objectName: "noMatchLine"
            text: Memories.noMatchLine
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            visible: Memories.noMatchLine.length > 0
        }

        ListView {
            objectName: "personMatches"
            width: parent.width
            height: 120
            clip: true
            model: Memories.matches
            delegate: Text {
                required property string id
                required property string kindLabel
                width: parent.width
                text: kindLabel
                color: Skin.ink
                font.pixelSize: Theme.sp(14)
            }
        }
    }
}
