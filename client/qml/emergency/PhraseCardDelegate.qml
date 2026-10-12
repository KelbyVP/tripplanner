pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

// Brief 23 PR 2 / K8. One phrasebook micro-card: the English line, the
// translation a stranger reads (18 dp bold), then the phonetic line. Every
// word arrives through the model from the EmergencyPort view model - the
// delegate paints no literals.
Rectangle {
    id: card
    required property var modelData
    objectName: "phraseCard"
    width: parent ? parent.width : 0
    implicitHeight: cardCol.implicitHeight + 24
    radius: 4
    color: Skin.card
    border.color: Skin.rule
    border.width: 1

    Column {
        id: cardCol
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        spacing: 4

        Text {
            objectName: "phraseEnglish"
            text: card.modelData.english
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            width: parent.width
            wrapMode: Text.WordWrap
        }

        Text {
            objectName: "phraseTranslated"
            text: card.modelData.translated
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(18)
            font.weight: Font.DemiBold
            width: parent.width
            wrapMode: Text.WordWrap
        }

        Text {
            objectName: "phrasePhonetic"
            text: card.modelData.phonetic
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            font.italic: true
            width: parent.width
            wrapMode: Text.WordWrap
        }
    }
}
