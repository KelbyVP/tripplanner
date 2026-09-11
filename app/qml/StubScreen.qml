import QtQuick
import TripPlanner.Skin
import TripPlanner.Today

// A destination that is not built yet. The caller supplies the copy, so this
// screen borrows nothing from another screen's ViewModel.
Item {
    id: stub
    property string title: ""
    property string line: ""

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    Column {
        anchors.centerIn: parent
        width: parent.width - 48
        spacing: 10
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: stub.title
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(22)
            font.weight: Font.Bold
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: stub.line
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
        }
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: Today.fixtureBanner
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(11)
        }
    }
}
