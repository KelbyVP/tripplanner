import QtQuick
import QtQuick.Controls

Item {
    id: splash
    anchors.fill: parent

    Rectangle {
        anchors.fill: parent
        color: "#0D1117"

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
                color: "#FFFFFF"
                font.family: "Inter"
                font.pixelSize: Theme.sp(24)
                font.bold: true
            }
        }
    }
}
