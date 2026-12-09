pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

Rectangle {
    id: sheet
    property string sheetTitle: ""
    property string sheetBody: ""
    signal closeRequested()

    visible: sheet.sheetBody.length > 0
    color: Skin.scrim

    MouseArea {
        anchors.fill: parent
        onClicked: sheet.closeRequested()
    }

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width - 48, Theme.dialogMaxWidth)
        height: contentCol.implicitHeight + 36
        radius: 8
        color: Skin.card
        border.color: Skin.rule
        border.width: 1

        MouseArea {
            anchors.fill: parent
            onClicked: sheet.closeRequested()
        }

        Column {
            id: contentCol
            anchors.centerIn: parent
            width: parent.width - 36
            spacing: 8

            Text {
                objectName: "whyTitle"
                width: parent.width
                text: sheet.sheetTitle
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
                font.bold: true
            }

            Text {
                objectName: "whyBody"
                width: parent.width
                text: sheet.sheetBody
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                wrapMode: Text.WordWrap
            }
        }
    }
}
