import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner

Item {
    id: leave
    signal backRequested()

    readonly property color stateBorder: leaveByVm.borderState === "alert" ? Theme.alert
                                       : leaveByVm.borderState === "warn" ? Theme.warn
                                       : Theme.bridgeAccent

    Rectangle {
        anchors.fill: parent
        color: Theme.bridgeGround
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            Button {
                text: "Back"
                onClicked: leave.backRequested()
            }
            Item { Layout.fillWidth: true }
            Text {
                text: leaveByVm.fixtureBanner
                color: Theme.bridgeText
                opacity: 0.7
                font.family: Theme.fontSans
                font.pixelSize: 11
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 120

            Rectangle {
                anchors.centerIn: parent
                width: Math.min(parent.width, 360)
                height: 110
                radius: 12
                color: Theme.bridgeGround
                border.color: leave.stateBorder
                border.width: 3

                Column {
                    anchors.centerIn: parent
                    spacing: 4
                    Row {
                        spacing: 12
                        anchors.horizontalCenter: parent.horizontalCenter
                        Text {
                            text: "LEAVE BY"
                            color: Theme.bridgeText
                            font.family: Theme.fontSans
                            font.pixelSize: 14
                            font.weight: Font.Medium
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Text {
                            // Fixed position large time (K / §6.2)
                            text: leaveByVm.leaveBy
                            color: Theme.bridgeText
                            font.family: Theme.titleFont()
                            font.pixelSize: 56
                            font.weight: Font.DemiBold
                        }
                        Text {
                            id: whyBtn
                            text: "?"
                            color: Theme.bridgeAccent
                            font.family: Theme.fontSans
                            font.pixelSize: 22
                            font.weight: Font.DemiBold
                            anchors.verticalCenter: parent.verticalCenter
                            MouseArea {
                                anchors.fill: parent
                                anchors.margins: -8
                                onClicked: whyPopup.visible = !whyPopup.visible
                            }
                        }
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: leaveByVm.slackLabel
                        color: Theme.bridgeText
                        font.family: Theme.fontSans
                        font.pixelSize: 18
                    }
                }
            }

            WhyPopover {
                id: whyPopup
                visible: false
                anchors.top: parent.top
                anchors.right: parent.right
                rows: leaveByVm.subtraction
            }
        }

        // Slack arc (simple arc meter)
        Item {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 180
            Layout.preferredHeight: 100
            Canvas {
                id: arc
                anchors.fill: parent
                onPaint: {
                    var ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)
                    ctx.lineWidth = 10
                    ctx.strokeStyle = Theme.groundRule
                    ctx.beginPath()
                    ctx.arc(width/2, height-10, 70, Math.PI, 0, false)
                    ctx.stroke()
                    var frac = Math.max(0, Math.min(1, leaveByVm.slackMinutes / 180))
                    ctx.strokeStyle = leave.stateBorder
                    ctx.beginPath()
                    ctx.arc(width/2, height-10, 70, Math.PI, Math.PI + Math.PI * frac, false)
                    ctx.stroke()
                }
            }
            Connections {
                target: leaveByVm
                function onChanged() { arc.requestPaint() }
                function onAlertChanged() { arc.requestPaint() }
            }
            Component.onCompleted: arc.requestPaint()
        }

        GrayGridMap {
            Layout.fillWidth: true
            Layout.preferredHeight: 180
            distanceKm: leaveByVm.distanceKm
        }

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: "⏱ " + leaveByVm.allAboard
                color: Theme.bridgeText
                font.family: Theme.fontSans
                font.pixelSize: 14
            }
            Item { Layout.fillWidth: true }
            Text {
                text: leaveByVm.shipTimeLabel
                color: Theme.bridgeText
                opacity: 0.7
                font.family: Theme.fontSans
                font.pixelSize: 12
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Button {
                text: leaveByVm.primaryAction
                Layout.preferredHeight: Theme.targetMin
            }
            Item { Layout.fillWidth: true }
            // Debug control for warn/alert demo
            ComboBox {
                model: ["ok", "warn", "alert"]
                Layout.preferredWidth: 120
                onActivated: leaveByVm.setDemoState(currentText)
            }
        }

        Item { Layout.fillHeight: true }
    }
}
