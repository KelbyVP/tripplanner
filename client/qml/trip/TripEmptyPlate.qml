pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import TripPlanner.Skin

// TP-13. Zero trips: one composition, brand + one line + New trip.
Rectangle {
    id: root
    objectName: "tripEmptyPlate"
    color: Skin.frameGround

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        preventStealing: true
    }

    ColumnLayout {
        width: Math.min(parent.width - Theme.pageInset * 2, 420)
        anchors.centerIn: parent
        spacing: Theme.sp(16)

        Text {
            text: TripGate.brandLine
            font.family: Skin.fontSerif
            font.pixelSize: Theme.sp(32)
            font.weight: Font.Bold
            color: Skin.frameInk
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
        }

        Text {
            text: TripGate.emptyLine
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(16)
            color: Skin.frameStatusInk
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
        }

        Item { Layout.preferredHeight: Theme.sp(8) }

        Rectangle {
            objectName: "tripEmptyCreate"
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Math.min(parent.width, 220)
            Layout.preferredHeight: Theme.sp(44)
            radius: 4
            color: Skin.navy

            Text {
                anchors.centerIn: parent
                text: TripGate.createLabel
                color: Skin.kraft
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(15)
            }

            MouseArea {
                anchors.fill: parent
                onClicked: TripGate.openCreate()
            }
        }

        Text {
            objectName: "tripEmptyAbout"
            Layout.alignment: Qt.AlignHCenter
            text: TripGate.settingsLabel
            color: Skin.frameStatusInk
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            MouseArea {
                anchors.fill: parent
                anchors.margins: -8
                onClicked: TripGate.openAbout()
            }
        }
    }
}
