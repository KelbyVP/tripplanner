import QtQuick
import TripPlanner

Item {
    id: card
    property string timeText
    property string nameText
    property string outfitText
    property string imageName
    signal tapped()

    width: 148
    height: 190

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusCard
        color: Theme.groundCard
        border.color: Theme.ornament ? Theme.accent : "transparent"
        border.width: Theme.ornament ? 1 : 0
    }

    Column {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 6

        Image {
            width: parent.width
            height: 88
            source: "qrc:/qt/qml/TripPlanner/assets/placeholders/" + card.imageName
            fillMode: Image.PreserveAspectCrop
        }

        Text {
            text: card.timeText
            color: Theme.textSecondary
            font.family: Theme.fontSans
            font.pixelSize: 12
            font.weight: Font.Medium
        }
        Text {
            text: card.nameText
            color: Theme.textPrimary
            font.family: Theme.titleFont()
            font.pixelSize: Theme.bodySize
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            width: parent.width
        }
        Text {
            text: card.outfitText
            color: Theme.textSecondary
            font.family: Theme.fontSans
            font.pixelSize: 12
        }
    }

    MouseArea {
        anchors.fill: parent
        onClicked: card.tapped()
    }
}
