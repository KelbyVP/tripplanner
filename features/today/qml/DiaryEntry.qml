pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

Item {
    id: entry
    required property int index
    required property string clock
    required property string meridiem
    required property string name
    required property string note
    required property string eyebrow
    required property bool critical
    required property color timeColor
    required property color nameColor
    required property color meridiemColor
    property string leaveByNote: ""

    height: Math.max(entry.critical ? Theme.diaryCriticalRowHeight : Theme.diaryRowHeight,
                     copy.implicitHeight + copy.y + 8)

    signal activated()

    Rectangle {
        x: Theme.ruleX
        width: 1
        height: entry.height
        color: Skin.marginRule
    }

    Item {
        id: timeBlock
        x: Theme.ruleX - Theme.gutter - width
        y: entry.critical ? 32 : 22
        width: clockText.width + 3 + meridiemText.width
        height: clockText.height

        Text {
            id: clockText
            text: entry.clock
            color: entry.timeColor
            font.family: Skin.fontSerif
            font.pixelSize: entry.critical ? Theme.sp(19) : Theme.sp(17)
            font.weight: Font.Bold
        }
        Text {
            id: meridiemText
            x: clockText.width + 3
            y: 6
            text: entry.meridiem
            color: entry.meridiemColor
            font.family: Skin.fontSerif
            font.pixelSize: Theme.sp(12)
        }
    }

    Column {
        id: copy
        x: Theme.ruleX + Theme.gutter
        y: 18
        width: entry.width - x - 20
        spacing: 1

        Text {
            visible: entry.eyebrow.length > 0
            text: entry.eyebrow
            color: Skin.penRed
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(10)
            font.weight: Font.Bold
            font.letterSpacing: 1.5
        }
        Text {
            width: parent.width
            text: entry.name
            color: entry.nameColor
            font.family: Skin.fontSerif
            font.pixelSize: entry.critical ? Theme.sp(24) : Theme.sp(20)
            font.weight: Font.Bold
            elide: Text.ElideRight
        }
        Text {
            width: parent.width
            text: entry.leaveByNote.length > 0 ? (entry.leaveByNote + " · " + entry.note) : entry.note
            color: Skin.muted
            font.family: Skin.fontSerif
            font.pixelSize: Theme.sp(14)
            elide: Text.ElideRight
        }
    }

    // The ruled line of the page, under every entry.
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 16
        anchors.rightMargin: 16
        height: 1
        color: Skin.rule
    }

    MouseArea {
        anchors.fill: parent
        onClicked: entry.activated()
    }
}
