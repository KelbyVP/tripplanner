import QtQuick
import QtQuick.Controls
import TripPlanner.Skin

Item {
    id: splash
    anchors.fill: parent

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft

        Column {
            anchors.centerIn: parent
            spacing: 24

            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                source: "qrc:/qt/qml/TripPlanner/assets/icons/app/app-icon-master.png"
                width: 96
                height: 96
                fillMode: Image.PreserveAspectFit
                smooth: true
                asynchronous: false
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: "Are We There Yet"
                color: Skin.ink
                font.family: "Inter"
                font.pixelSize: Theme.sp(24)
                font.bold: true
            }
        }
    }
}
