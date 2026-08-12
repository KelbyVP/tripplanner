import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner

// Jill "Today at a glance" — matches docs/jill-review/mockups/screens.html #s1
// Content-card copy is design-fixture Jill mock text (excluded from chrome word-budget).
Item {
    id: today
    signal requestLeaveBy()

    Rectangle {
        anchors.fill: parent
        color: Theme.jillGround
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: width
        contentHeight: column.implicitHeight + 20
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: column
            width: flick.width
            spacing: 0

            // Status-ish strip
            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: 28
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 20
                    anchors.verticalCenter: parent.verticalCenter
                    text: "9:14"
                    color: Theme.jillInk
                    font.family: Theme.fontSans
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                }
                Text {
                    anchors.right: parent.right
                    anchors.rightMargin: 20
                    anchors.verticalCenter: parent.verticalCenter
                    text: "● ●"
                    color: Theme.jillMuted
                    font.family: Theme.fontSans
                    font.pixelSize: 10
                }
            }

            Column {
                Layout.fillWidth: true
                Layout.leftMargin: 18
                Layout.rightMargin: 18
                spacing: 2
                Text {
                    text: todayVm.tripLabel
                    color: Theme.jillMuted
                    font.family: Theme.fontSans
                    font.pixelSize: 12
                }
                Text {
                    text: "Good morning, Jill"
                    color: Theme.jillInk
                    font.family: Theme.fontSans
                    font.pixelSize: 22
                    font.weight: Font.Bold
                }
            }

            Item { Layout.preferredHeight: 12; Layout.fillWidth: true }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 14
                Layout.rightMargin: 14
                spacing: 10

                // Teal Today card → Leave-by
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: tealCol.implicitHeight + 28
                    radius: Theme.radiusCard
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: Theme.jillTeal }
                        GradientStop { position: 1.0; color: Theme.jillTealEnd }
                    }
                    Column {
                        id: tealCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 14
                        spacing: 4
                        Text {
                            text: "TODAY"
                            color: "#ffffff"
                            opacity: 0.85
                            font.family: Theme.fontSans
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.2
                        }
                        Text {
                            text: todayVm.portTitle
                            color: "#ffffff"
                            font.family: Theme.fontSans
                            font.pixelSize: 15
                            font.weight: Font.Bold
                        }
                        Text {
                            width: parent.width
                            wrapMode: Text.WordWrap
                            text: todayVm.ashoreMeta
                            color: "#ffffff"
                            opacity: 0.95
                            font.family: Theme.fontSans
                            font.pixelSize: 12
                            lineHeight: 1.35
                        }
                        Item { height: 4; width: 1 }
                        Rectangle {
                            height: 22
                            width: weatherTxt.implicitWidth + 16
                            radius: 11
                            color: "#40ffffff"
                            Text {
                                id: weatherTxt
                                anchors.centerIn: parent
                                text: todayVm.weather
                                color: "#ffffff"
                                font.family: Theme.fontSans
                                font.pixelSize: 10
                                font.weight: Font.Bold
                            }
                        }
                    }
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: today.requestLeaveBy()
                    }
                }

                // Soft-coral Needs a look
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: lookCol.implicitHeight + 24
                    radius: Theme.radiusCard
                    color: Theme.jillSoftCoral
                    Column {
                        id: lookCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 14
                        spacing: 3
                        Text {
                            text: "NEEDS A LOOK"
                            color: "#cc4444"
                            font.family: Theme.fontSans
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.0
                        }
                        Text {
                            text: todayVm.needsLookTitle
                            color: Theme.jillInk
                            font.family: Theme.fontSans
                            font.pixelSize: 13
                            font.weight: Font.Bold
                        }
                        Text {
                            width: parent.width
                            wrapMode: Text.WordWrap
                            text: todayVm.needsLookMeta
                            color: Theme.jillMuted
                            font.family: Theme.fontSans
                            font.pixelSize: 12
                        }
                    }
                }

                // White This evening
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: eveCol.implicitHeight + 20
                    radius: Theme.radiusCard
                    color: "#ffffff"
                    border.color: "#f0ebe3"
                    border.width: 1
                    Column {
                        id: eveCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 14
                        spacing: 0
                        Text {
                            text: "THIS EVENING"
                            color: Theme.jillMuted
                            font.family: Theme.fontSans
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.0
                            bottomPadding: 4
                        }
                        Repeater {
                            model: todayVm.eveningRows
                            delegate: Column {
                                width: eveCol.width
                                Rectangle {
                                    width: parent.width
                                    height: 1
                                    color: "#f0ebe3"
                                    visible: index > 0
                                }
                                Row {
                                    width: parent.width
                                    spacing: 10
                                    topPadding: 8
                                    bottomPadding: 8
                                    Rectangle {
                                        width: 10; height: 10; radius: 5
                                        anchors.verticalCenter: parent.verticalCenter
                                        color: modelData.dot === "warn" ? Theme.jillWarnDot : Theme.jillOkDot
                                    }
                                    Column {
                                        spacing: 2
                                        Text {
                                            text: modelData.title
                                            color: Theme.jillInk
                                            font.family: Theme.fontSans
                                            font.pixelSize: 13
                                            font.weight: Font.Bold
                                        }
                                        Text {
                                            text: modelData.meta
                                            color: Theme.jillMuted
                                            font.family: Theme.fontSans
                                            font.pixelSize: 11
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Gold cash card
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: cashCol.implicitHeight + 24
                    radius: Theme.radiusCard
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: Theme.jillGold }
                        GradientStop { position: 1.0; color: Theme.jillGoldEnd }
                    }
                    Column {
                        id: cashCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 14
                        spacing: 3
                        Text {
                            text: "CASH FOR CANADA"
                            color: Theme.jillInk
                            opacity: 0.85
                            font.family: Theme.fontSans
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.0
                        }
                        Text {
                            text: todayVm.cashTitle
                            color: Theme.jillInk
                            font.family: Theme.fontSans
                            font.pixelSize: 15
                            font.weight: Font.Bold
                        }
                        Text {
                            text: todayVm.cashMeta
                            color: Theme.jillInk
                            opacity: 0.9
                            font.family: Theme.fontSans
                            font.pixelSize: 12
                        }
                    }
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: todayVm.fixtureBanner
                    color: Theme.jillMuted2
                    font.family: Theme.fontSans
                    font.pixelSize: 10
                    topPadding: 4
                }

                Item { Layout.preferredHeight: 8; Layout.fillWidth: true }
            }
        }
    }
}
