pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner

// Page ground is Skin.navy. Numbers come from LeaveBy.
Item {
    id: leave
    objectName: "leaveByScreen"
    signal backRequested()

    Rectangle {
        anchors.fill: parent
        color: Skin.navy
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: width
        contentHeight: col.height + 24
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: col
            width: flick.width
            spacing: 0

            Item {
                width: parent.width
                height: 28
                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: Theme.pageInset
                    anchors.verticalCenter: parent.verticalCenter
                    text: LeaveBy.clockLine
                    color: Skin.frame
                    font.family: Skin.fontSans
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                }
                Text {
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.pageInset
                    anchors.verticalCenter: parent.verticalCenter
                    text: LeaveBy.positionLabel
                    color: Skin.frame
                    font.family: Skin.fontSans
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                }
            }

            Column {
                x: Theme.leaveByInset
                width: parent.width - 2 * Theme.leaveByInset
                spacing: 4
                topPadding: 8
                Text {
                    text: LeaveBy.liveLine
                    color: Skin.frame
                    font.family: Skin.fontSans
                    font.pixelSize: 12
                }
                Text {
                    text: LeaveBy.pageTitle
                    color: Skin.frame
                    font.family: Skin.fontSans
                    font.pixelSize: 22
                    font.weight: Font.Bold
                }
            }

            Item { width: parent.width; height: 14 }

            Column {
                x: Theme.leaveByCardInset
                width: parent.width - 2 * Theme.leaveByCardInset
                spacing: 10

                Rectangle {
                    objectName: "leaveByCard"
                    width: parent.width
                    height: coralCol.implicitHeight + 40
                    radius: Skin.radiusCard
                    color: LeaveBy.borderColor

                    Column {
                        id: coralCol
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 6
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.leaveByLabel
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.2
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.leaveBy
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: 36
                            font.weight: Font.DemiBold
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.leaveByMeta
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: 12
                        }
                    }
                }

                Rectangle {
                    width: parent.width
                    height: locCol.implicitHeight + 28
                    radius: Skin.radiusCard
                    color: Skin.ink
                    Column {
                        id: locCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 14
                        spacing: 6
                        Text {
                            text: LeaveBy.locationTitle
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: 14
                            font.weight: Font.Bold
                        }
                        Text {
                            width: parent.width
                            wrapMode: Text.WordWrap
                            text: LeaveBy.locationMeta
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: 12
                        }
                        Rectangle {
                            id: track
                            width: parent.width
                            height: 8
                            radius: 4
                            color: Skin.rule
                            Rectangle {
                                width: track.width * LeaveBy.journeyProgress
                                height: parent.height
                                radius: 4
                                color: Skin.frame
                            }
                        }
                        Text {
                            text: LeaveBy.slackLine
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: 11
                        }
                    }
                }

                Rectangle {
                    width: parent.width
                    height: groupCol.implicitHeight + 20
                    radius: Skin.radiusCard
                    color: Skin.card
                    Column {
                        id: groupCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 14
                        spacing: 0
                        Text {
                            text: LeaveBy.groupTitle
                            color: Skin.navy
                            font.family: Skin.fontSans
                            font.pixelSize: 10
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.0
                            bottomPadding: 4
                        }
                        Repeater {
                            model: LeaveBy.groupRows
                            delegate: Row {
                                id: groupRow
                                required property color dotColor
                                required property string line

                                width: groupCol.width
                                spacing: 10
                                topPadding: 8
                                bottomPadding: 8
                                Rectangle {
                                    width: 10; height: 10; radius: 5
                                    anchors.verticalCenter: parent.verticalCenter
                                    color: groupRow.dotColor
                                }
                                Text {
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: groupRow.line
                                    color: Skin.ink
                                    font.family: Skin.fontSans
                                    font.pixelSize: 12
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    width: parent.width
                    height: standCol.implicitHeight + 28
                    radius: Skin.radiusCard
                    color: Skin.ink
                    border.color: Skin.muted
                    border.width: 1
                    Column {
                        id: standCol
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 4
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.standbyTitle
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: 13
                            font.weight: Font.Bold
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.standbyMeta
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: 12
                        }
                    }
                }

                Item {
                    width: parent.width
                    height: 36
                    Text {
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        text: LeaveBy.backLabel
                        color: Skin.frame
                        font.family: Skin.fontSans
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -8
                            onClicked: leave.backRequested()
                        }
                    }
                    Text {
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        text: LeaveBy.fixtureBanner
                        color: Skin.frame
                        font.family: Skin.fontSans
                        font.pixelSize: 10
                    }
                }

                Item { width: parent.width; height: 8 }
            }
        }
    }
}
