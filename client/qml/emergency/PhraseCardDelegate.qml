pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

// Brief 23 K8. Three-line micro-card: English small/muted on top, the
// translated phrase 18 dp bold in Skin.ink, phonetics italic Skin.muted.
Rectangle {
    id: card
    required property string category
    required property string english
    required property string translated
    required property string phonetic

    width: parent ? parent.width : 0
    height: Theme.sp(1) * 3 + col.implicitHeight + 20
    radius: 4
    color: Skin.card
    border.color: Skin.rule
    border.width: 1

    Column {
        id: col
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2

        Text {
            width: parent.width
            text: card.english
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(13)
            elide: Text.ElideRight
        }
        Text {
            width: parent.width
            text: card.translated
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(18)
            font.weight: Font.Bold
            elide: Text.ElideRight
        }
        Text {
            width: parent.width
            text: card.phonetic
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(13)
            font.italic: true
            elide: Text.ElideRight
        }
    }
}
