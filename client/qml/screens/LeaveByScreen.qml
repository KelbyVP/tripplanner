import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner

// Jill "Get-back-to-ship alerts" — matches screens.html #s2
Item {
    id: leave
    signal backRequested()

    Rectangle {
        anchors.fill: parent
        color: Theme.jillNavy
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: width
        contentHeight: col.implicitHeight + 24
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: col
            width: flick.width
            spacing: 0

            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 28
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 20
                    anchors.verticalCenter: parent.verticalCenter
                    text: "2:47"
                    color: "#ffffff"
                    font.family: Theme.fontSans
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                }
                Text {
                    anchors.right: parent.right
                    anchors.rightMargin: 20
                    anchors.verticalCenter: parent.verticalCenter
                    text: "GPS"
                    color: Theme.jillLive
                    font.family: Theme.fontSans
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                }
            }

            Column {
                Layout.fillWidth: true
                Layout.leftMargin: 18
                Layout.rightMargin: 18
                Layout.topMargin: 8
                spacing: 4
                Text {
                    text: "Live · works without signal"
                    color: Theme.jillLive
                    font.family: Theme.fontSans
                    font.pixelSize: 12
                }
                Text {
                    text: "Time to start back"
                    color: "#ffffff"
                    font.family: Theme.fontSans
                    font.pixelSize: 22
                    font.weight: Font.Bold
                }
            }

            Item { Layout.preferredHeight: 14; Layout.fillWidth: true }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 14
                Layout.rightMargin: 14
                spacing: 10

                // Coral Leave-by card
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: coralCol.implicitHeight + 40
                    radius: Theme.radiusCard
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: Theme.jillCoral }
                        GradientStop { position: 1.0; color: Theme.jillCoralEnd }
                    }
                    Column {
                        id: coralCol
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 6
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "LEAVE BY"
                            color: "#ffffff"
                            opacity: 0.9
                            font.family: Theme.fontSans
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.2
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: leaveByVm.leaveBy
                            color: "#ffffff"
                            font.family: Theme.fontSans
                            font.pixelSize: 36
                            font.weight: Font.Black
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: leaveByVm.leaveByMeta
                            color: "#ffffff"
                            opacity: 0.95
                            font.family: Theme.fontSans
                            font.pixelSize: 12
                        }
                    }
                }

                // Dark location + progress
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: locCol.implicitHeight + 28
                    radius: Theme.radiusCard
                    color: Theme.jillNavyCard
                    Column {
                        id: locCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 14
                        spacing: 6
                        Text {
                            text: leaveByVm.locationTitle
                            color: "#ffffff"
                            font.family: Theme.fontSans
                            font.pixelSize: 14
                            font.weight: Font.Bold
                        }
                        Text {
                            width: parent.width
                            wrapMode: Text.WordWrap
                            text: leaveByVm.locationMeta
                            color: "#ffffff"
                            opacity: 0.9
                            font.family: Theme.fontSans
                            font.pixelSize: 12
                        }
                        Rectangle {
                            width: parent.width
                            height: 8
                            radius: 4
                            color: "#4dffffff"
                            Rectangle {
                                width: parent.width * 0.62
                                height: parent.height
                                radius: 4
                                color: "#ffffff"
                            }
                        }
                        Text {
                            text: leaveByVm.slackLine
                            color: "#ffffff"
                            opacity: 0.85
                            font.family: Theme.fontSans
                            font.pixelSize: 11
                        }
                    }
                }

                // Soft group card
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: groupCol.implicitHeight + 20
                    radius: Theme.radiusCard
                    color: Theme.jillSoft
                    Column {
                        id: groupCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 14
                        spacing: 0
                        Text {
                            text: "YOUR GROUP"
                            color: Theme.jillTeal
                            font.family: Theme.fontSans
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.0
                            bottomPadding: 4
                        }
                        Repeater {
                            model: leaveByVm.groupRows
                            delegate: Row {
                                width: groupCol.width
                                spacing: 10
                                topPadding: 8
                                bottomPadding: 8
                                Rectangle {
                                    width: 10; height: 10; radius: 5
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: modelData.dot === "warn" ? Theme.jillWarnDot : Theme.jillOkDot
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: modelData.line
                                    color: Theme.jillInk
                                    font.family: Theme.fontSans
                                    font.pixelSize: 12
                                }
                            }
                        }
                    }
                }

                // Navy standby
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: standCol.implicitHeight + 28
                    radius: Theme.radiusCard
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: "#1b3a4b" }
                        GradientStop { position: 1.0; color: "#264653" }
                    }
                    border.color: "#355a68"
                    border.width: 1
                    Column {
                        id: standCol
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 4
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "Port agent · on standby"
                            color: "#ffffff"
                            font.family: Theme.fontSans
                            font.pixelSize: 13
                            font.weight: Font.Bold
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: "Shown if you fall behind"
                            color: "#ffffff"
                            opacity: 0.85
                            font.family: Theme.fontSans
                            font.pixelSize: 12
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Button {
                        text: "Back"
                        onClicked: leave.backRequested()
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: leaveByVm.fixtureBanner
                        color: Theme.jillLive
                        opacity: 0.7
                        font.family: Theme.fontSans
                        font.pixelSize: 10
                    }
                }

                Item { Layout.preferredHeight: 8; Layout.fillWidth: true }
            }
        }
    }
}
