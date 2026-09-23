pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import TripPlanner.Skin

// Settings / About: brand + installed version. Opened from the frame.
Rectangle {
    id: root
    objectName: "aboutSheet"
    color: Skin.frameGround

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        preventStealing: true
        onClicked: TripGate.closeAbout()
    }

    ColumnLayout {
        width: Math.min(parent.width - Theme.pageInset * 2, 420)
        anchors.centerIn: parent
        spacing: Theme.sp(12)

        Text {
            text: TripGate.aboutTitle
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            color: Skin.frameStatusInk
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
        }

        Text {
            text: TripGate.brandLine
            font.family: Skin.fontSerif
            font.pixelSize: Theme.sp(28)
            font.weight: Font.Bold
            color: Skin.frameInk
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
        }

        Text {
            objectName: "aboutVersion"
            text: TripGate.versionLine
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(16)
            color: Skin.frameStatusInk
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
        }

        Item { Layout.preferredHeight: Theme.sp(8) }

        Rectangle {
            objectName: "aboutClose"
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: Math.min(parent.width, 180)
            Layout.preferredHeight: Theme.sp(40)
            radius: 4
            color: Skin.navy

            Text {
                anchors.centerIn: parent
                text: TripGate.cancelLabel
                color: Skin.kraft
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(15)
            }

            MouseArea {
                anchors.fill: parent
                onClicked: TripGate.closeAbout()
            }
        }
    }
}
