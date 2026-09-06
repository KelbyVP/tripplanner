pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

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
                    font.pixelSize: Theme.sp(11)
                    font.weight: Font.DemiBold
                }
                // app-spec 5.2's strip sits beside the fix, so a stale screen
                // says so where the traveller is already reading the clock.
                Row {
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.pageInset
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8
                    Text {
                        text: LeaveBy.syncChip
                        visible: LeaveBy.syncChip !== ""
                        color: Skin.frame
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.weight: Font.DemiBold
                    }
                    Text {
                        text: LeaveBy.positionLabel
                        color: Skin.frame
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.weight: Font.DemiBold
                    }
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
                    font.pixelSize: Theme.sp(12)
                }
                Text {
                    text: LeaveBy.pageTitle
                    color: Skin.frame
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(22)
                    font.weight: Font.Bold
                }
            }

            Item { width: parent.width; height: 14 }

            Column {
                x: Theme.leaveByCardInset
                width: parent.width - 2 * Theme.leaveByCardInset
                spacing: 10

                Rectangle {
                    id: leaveByCard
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
                            font.pixelSize: Theme.sp(10)
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.2
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.leaveBy
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(36)
                            font.weight: Font.DemiBold
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.leaveByMeta
                            visible: LeaveBy.leaveByMeta !== ""
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }
                        // K6. A screen with no leave-by says why rather than
                        // leaving a blank numeral to be read as a zero.
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.unavailableReason
                            visible: LeaveBy.unavailableReason !== ""
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }
                        // K18. A denied alarm permission is a painted state,
                        // not a log line: a traveller who believes an alarm
                        // will fire, and gets none, is worse off than one who
                        // never expected it. Silent when an alarm is standing
                        // and on a build that raises none.
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.alarmState
                            visible: LeaveBy.alarmState === "off-no-permission"
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            font.weight: Font.DemiBold
                        }
                        // app-spec 6.2's subtraction column, behind a disclosure
                        // so the numeral keeps the card at rest. The affordance
                        // is a bind, never a literal: the word-budget gate
                        // measures exactly its budget today.
                        Text {
                            id: disclosure
                            anchors.horizontalCenter: parent.horizontalCenter
                            property bool open: false

                            text: LeaveBy.subtractionLabel
                            visible: subRepeater.count > 0
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(13)
                            font.weight: Font.DemiBold
                            MouseArea {
                                anchors.fill: parent
                                anchors.margins: -10
                                onClicked: disclosure.open = !disclosure.open
                            }
                        }
                        Column {
                            id: subCol
                            // Sized off the card, never off coralCol: the card's
                            // own height is coralCol's implicit height, so a
                            // width read the other way would be a binding loop.
                            width: leaveByCard.width - 2 * Theme.leaveByCardInset
                            spacing: 2
                            visible: disclosure.open && disclosure.visible
                            Repeater {
                                id: subRepeater
                                objectName: "subtractionRows"
                                model: LeaveBy.subtractionRows
                                delegate: Item {
                                    id: subRow
                                    required property string label
                                    required property string text

                                    width: subCol.width
                                    height: 18
                                    Text {
                                        anchors.left: parent.left
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: subRow.label
                                        color: Skin.frame
                                        font.family: Skin.fontSans
                                        font.pixelSize: Theme.sp(11)
                                    }
                                    Text {
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: subRow.text
                                        color: Skin.frame
                                        font.family: Skin.fontSans
                                        font.pixelSize: Theme.sp(11)
                                        font.weight: Font.DemiBold
                                    }
                                }
                            }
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
                        // K16. The engine names no last-known place yet, so an
                        // empty title collapses rather than leaving a gap that
                        // reads as a missing word.
                        Text {
                            text: LeaveBy.locationTitle
                            visible: LeaveBy.locationTitle !== ""
                            height: visible ? implicitHeight : 0
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(14)
                            font.weight: Font.Bold
                        }
                        Text {
                            width: parent.width
                            wrapMode: Text.WordWrap
                            text: LeaveBy.locationMeta
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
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
                            font.pixelSize: Theme.sp(11)
                        }
                    }
                }

                // Brief 14 K17. Nobody has shared, so there is no card - not a
                // heading over blank space, which reads as a card that failed
                // to load rather than as a group nobody has joined.
                Rectangle {
                    width: parent.width
                    height: groupCol.implicitHeight + 20
                    visible: LeaveBy.hasGroup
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
                            font.pixelSize: Theme.sp(10)
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.0
                            bottomPadding: 4
                        }
                        Repeater {
                            objectName: "groupRows"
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
                                    font.pixelSize: Theme.sp(12)
                                }
                            }
                        }
                    }
                }

                // Brief 14 K17, K19, K25. Four share slots and the one line a
                // refused tap paints. It follows the leave-by cue rather than
                // the card above it: a sea day has nothing to be near or late
                // for, so it offers no tap at all. The refusal is absent until
                // something is refused, so the row costs no at-rest word.
                Column {
                    id: shareCol
                    width: parent.width
                    visible: LeaveBy.hasLeaveBy
                    spacing: 6

                    // One slot body, four slots. The label is a bind rather than
                    // a literal for the same reason subtractionLabel is: the
                    // word gate counts what a screen paints, and these four are
                    // the nine words K22 spends.
                    component ShareSlot: Rectangle {
                        id: slot
                        property alias label: caption.text
                        property string verb

                        width: (shareCol.width - 24) / 4
                        height: 34
                        radius: Skin.radiusCard
                        color: Skin.card
                        border.color: Skin.rule
                        border.width: 1
                        Text {
                            id: caption
                            anchors.centerIn: parent
                            width: slot.width - 8
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                            color: Skin.navy
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            font.weight: Font.DemiBold
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: LeaveBy.shareStatus(slot.verb)
                        }
                    }

                    Row {
                        width: parent.width
                        spacing: 8
                        ShareSlot {
                            label: LeaveBy.shareHeadingBackLabel
                            verb: "heading_back"
                        }
                        ShareSlot {
                            label: LeaveBy.shareAtPierLabel
                            verb: "at_pier"
                        }
                        ShareSlot {
                            label: LeaveBy.shareStillOutLabel
                            verb: "still_out"
                        }
                        ShareSlot {
                            label: LeaveBy.shareStopLabel
                            verb: "stopped"
                        }
                    }
                    Text {
                        width: parent.width
                        text: LeaveBy.shareRefusalLine
                        visible: text.length > 0
                        wrapMode: Text.WordWrap
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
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
                            font.pixelSize: Theme.sp(13)
                            font.weight: Font.Bold
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.standbyMeta
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }
                        // K11. The agent the curated pack names for this port,
                        // and nothing when it names none.
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.portAgent
                            visible: LeaveBy.portAgent !== ""
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            font.weight: Font.DemiBold
                        }
                    }
                }

                // R5. One control, and the engine decides what it says: a taxi
                // against a live alert, otherwise the walk back.
                Rectangle {
                    objectName: "leaveByPrimaryAction"
                    width: parent.width
                    height: 44
                    radius: Skin.radiusCard
                    color: Skin.card
                    Text {
                        anchors.centerIn: parent
                        text: LeaveBy.primaryAction
                        color: Skin.navy
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        font.weight: Font.Bold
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
                        font.pixelSize: Theme.sp(14)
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
                        font.pixelSize: Theme.sp(10)
                    }
                }

                // K16. The phone's own clock at the foot, so the traveller can
                // see which of the two the numeral above is in. Absent under
                // look-lock, where a running clock would move every screenshot.
                Item {
                    width: parent.width
                    height: LeaveBy.deviceClockLine === "" ? 0 : 18
                    Text {
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        text: LeaveBy.deviceClockLine
                        visible: LeaveBy.deviceClockLine !== ""
                        color: Skin.frame
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(10)
                    }
                }

                Item { width: parent.width; height: 8 }
            }
        }
    }
}
