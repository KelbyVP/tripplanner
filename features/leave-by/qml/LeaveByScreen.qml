pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.LeaveBy

// Page ground matches the active skin. Numbers and copy come from LeaveBy.
Item {
    id: leave
    objectName: "leaveByScreen"
    property bool subtractionExpanded: true
    focus: true
    Keys.onEscapePressed: leave.backRequested()
    signal backRequested()

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    JournalGrain {
        anchors.fill: parent
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: width
        contentHeight: col.height + 32
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: col
            width: flick.width
            spacing: 12

            // Top Navigation & Header Bar
            Item {
                width: parent.width
                height: 44

                // Top-left prominent Back button
                MouseArea {
                    id: backButton
                    anchors.left: parent.left
                    anchors.leftMargin: Theme.pageInset
                    anchors.verticalCenter: parent.verticalCenter
                    width: backRow.width + 16
                    height: 36
                    onClicked: leave.backRequested()

                    Row {
                        id: backRow
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 8

                        Item {
                            width: 10
                            height: 14
                            anchors.verticalCenter: parent.verticalCenter
                            Rectangle {
                                width: 8
                                height: 2
                                radius: 1
                                color: Skin.ink
                                rotation: -40
                                x: 1
                                y: 3
                            }
                            Rectangle {
                                width: 8
                                height: 2
                                radius: 1
                                color: Skin.ink
                                rotation: 40
                                x: 1
                                y: 8
                            }
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: LeaveBy.backLabel
                            color: Skin.ink
                            font.family: Skin.fontSerif
                            font.pixelSize: Theme.sp(16)
                            font.weight: Font.Bold
                        }
                    }
                }

                // Right indicators: Sync chip, fixture banner, position (hidden when "No fix")
                Row {
                    anchors.right: parent.right
                    anchors.rightMargin: Theme.pageInset
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8

                    Text {
                        text: LeaveBy.syncChip
                        visible: LeaveBy.syncChip !== ""
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.weight: Font.DemiBold
                    }

                    Text {
                        text: LeaveBy.fixtureBanner
                        visible: LeaveBy.fixtureBanner !== ""
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(10)
                    }

                    Text {
                        text: LeaveBy.positionLabel
                        visible: LeaveBy.hasPosition
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.weight: Font.DemiBold
                    }
                }
            }

            // Side-by-side Dual Clock Comparison Card
            Item {
                width: parent.width
                height: 40

                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.leftMargin: Theme.leaveByCardInset
                    anchors.rightMargin: Theme.leaveByCardInset
                    anchors.fill: parent
                    radius: Skin.radiusCard
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Row {
                        anchors.centerIn: parent
                        spacing: 16

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: LeaveBy.clockLine
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            font.weight: Font.DemiBold
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            visible: text !== ""
                            text: LeaveBy.clockChangeAdvisory
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        Rectangle {
                            width: 1
                            height: 16
                            color: Skin.rule
                            anchors.verticalCenter: parent.verticalCenter
                            visible: LeaveBy.deviceClockLine !== ""
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: LeaveBy.deviceClockLine
                            visible: LeaveBy.deviceClockLine !== ""
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }
                    }
                }
            }

            // Page Title
            Column {
                x: Theme.leaveByInset
                width: parent.width - 2 * Theme.leaveByInset
                spacing: 2

                Text {
                    text: LeaveBy.liveLine
                    color: Skin.penRed
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(10)
                    font.weight: Font.Bold
                    font.letterSpacing: 1.0
                }
                Text {
                    text: LeaveBy.pageTitle
                    color: Skin.ink
                    font.family: Skin.fontSerif
                    font.pixelSize: Theme.sp(22)
                    font.weight: Font.Bold
                }
            }

            // Consolidated Departure & Travel Card
            Rectangle {
                id: departureCard
                x: Theme.leaveByCardInset
                width: parent.width - 2 * Theme.leaveByCardInset
                height: cardCol.implicitHeight + 36
                radius: Skin.radiusCard
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Rectangle {
                    id: leaveByCard
                    objectName: "leaveByCard"
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.right: parent.right
                    height: 4
                    color: LeaveBy.borderColor
                    radius: Skin.radiusCard
                }

                Column {
                    id: cardCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 18
                    spacing: 12

                    // Primary Departure Block
                    Column {
                        width: parent.width
                        spacing: 4

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.leaveByLabel
                            color: Skin.penRed
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            font.weight: Font.Bold
                            font.letterSpacing: 1.5
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.leaveBy
                            color: Skin.ink
                            font.family: Skin.fontSerif
                            font.pixelSize: Theme.sp(42)
                            font.weight: Font.Bold
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.leaveByMeta
                            visible: LeaveBy.leaveByMeta !== ""
                            color: Skin.muted
                            font.family: Skin.fontSerif
                            font.pixelSize: Theme.sp(13)
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.unavailableReason
                            visible: LeaveBy.unavailableReason !== ""
                            color: Skin.penRed
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: LeaveBy.alarmState
                            visible: LeaveBy.alarmPermissionDenied
                            color: Skin.penRed
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            font.weight: Font.DemiBold
                        }
                    }

                    // Rule Divider
                    Rectangle {
                        width: parent.width
                        height: 1
                        color: Skin.rule
                    }

                    // Mode (Walk / Taxi) and Personal Buffer (-5m / +5m) controls
                    Row {
                        objectName: "leaveByControlsRow"
                        width: parent.width
                        spacing: 8
                        visible: LeaveBy.hasLeaveBy

                        Rectangle {
                            objectName: "leaveByWalkMode"
                            width: walkText.implicitWidth + 20
                            height: Math.max(32, Math.ceil(Theme.sp(26)))
                            radius: 6
                            color: LeaveBy.currentMode !== "taxi"
                                ? Skin.tabChoiceOn : Skin.tabChoiceOff
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                id: walkText
                                anchors.centerIn: parent
                                text: LeaveBy.walkModeLabel
                                color: LeaveBy.currentMode !== "taxi"
                                    ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                                font.weight: Font.DemiBold
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: LeaveBy.chooseMode("walk")
                            }
                        }

                        Rectangle {
                            objectName: "leaveByTaxiMode"
                            width: taxiText.implicitWidth + 20
                            height: Math.max(32, Math.ceil(Theme.sp(26)))
                            radius: 6
                            color: LeaveBy.currentMode === "taxi"
                                ? Skin.tabChoiceOn : Skin.tabChoiceOff
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                id: taxiText
                                anchors.centerIn: parent
                                text: LeaveBy.taxiModeLabel
                                color: LeaveBy.currentMode === "taxi"
                                    ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                                font.weight: Font.DemiBold
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: LeaveBy.chooseMode("taxi")
                            }
                        }

                        Rectangle {
                            objectName: "leaveByBufferMinus"
                            width: minusText.implicitWidth + 16
                            height: Math.max(32, Math.ceil(Theme.sp(26)))
                            radius: 6
                            color: Skin.tabChoiceOff
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                id: minusText
                                anchors.centerIn: parent
                                text: LeaveBy.bufferMinusLabel
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                                font.weight: Font.DemiBold
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: LeaveBy.adjustBuffer(-5)
                            }
                        }

                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: LeaveBy.bufferValueLine
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        Rectangle {
                            objectName: "leaveByBufferPlus"
                            width: plusText.implicitWidth + 16
                            height: Math.max(32, Math.ceil(Theme.sp(26)))
                            radius: 6
                            color: Skin.tabChoiceOff
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                id: plusText
                                anchors.centerIn: parent
                                text: LeaveBy.bufferPlusLabel
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                                font.weight: Font.DemiBold
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: LeaveBy.adjustBuffer(5)
                            }
                        }
                    }

                    // Step-by-step Subtraction Breakdown (? toggle)
                    Column {
                        width: parent.width
                        spacing: 6

                        Row {
                            width: parent.width
                            spacing: 6

                            Rectangle {
                                objectName: "leaveBySubtractionToggle"
                                width: Math.max(24, Math.ceil(Theme.sp(22)))
                                height: Math.max(24, Math.ceil(Theme.sp(22)))
                                radius: height / 2
                                color: Skin.tabChoiceOff
                                border.color: Skin.penRed
                                border.width: 1

                                Text {
                                    anchors.centerIn: parent
                                    text: LeaveBy.subtractionLabel
                                    color: Skin.penRed
                                    font.family: Skin.fontSans
                                    font.pixelSize: Theme.sp(12)
                                    font.weight: Font.Bold
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    anchors.margins: -6
                                    onClicked: leave.subtractionExpanded = !leave.subtractionExpanded
                                }
                            }
                        }

                        Column {
                            width: parent.width
                            spacing: 4
                            visible: leave.subtractionExpanded

                            Repeater {
                                id: subRepeater
                                objectName: "subtractionRows"
                                model: LeaveBy.subtractionRows
                                delegate: Item {
                                    id: subRow
                                    required property string label
                                    required property string text
                                    required property int index

                                    width: cardCol.width - 36
                                    height: Math.max(20, Math.ceil(Theme.sp(18)))

                                    Text {
                                        anchors.left: parent.left
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: subRow.label
                                        color: Skin.muted
                                        font.family: Skin.fontSans
                                        font.pixelSize: Theme.sp(12)
                                        font.weight: subRow.index === 3 ? Font.Bold : Font.Normal
                                    }
                                    Text {
                                        anchors.right: parent.right
                                        anchors.verticalCenter: parent.verticalCenter
                                        text: subRow.text
                                        color: Skin.ink
                                        font.family: Skin.fontSans
                                        font.pixelSize: Theme.sp(12)
                                        font.weight: subRow.index === 3 ? Font.Bold : Font.DemiBold
                                    }
                                }
                            }
                        }
                    }

                    // Rule Divider
                    Rectangle {
                        width: parent.width
                        height: 1
                        color: Skin.rule
                    }

                    // Location, Route & Travel Progress
                    Column {
                        width: parent.width
                        spacing: 6

                        Text {
                            text: LeaveBy.locationTitle
                            visible: LeaveBy.locationTitle !== ""
                            color: Skin.ink
                            font.family: Skin.fontSerif
                            font.pixelSize: Theme.sp(15)
                            font.weight: Font.Bold
                        }
                        Text {
                            width: parent.width
                            wrapMode: Text.WordWrap
                            text: LeaveBy.locationMeta
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }
                        Rectangle {
                            id: track
                            objectName: "leaveBySlackBar"
                            width: parent.width
                            height: 8
                            radius: 4
                            color: Skin.rule
                            Rectangle {
                                width: track.width * (LeaveBy.journeyProgress > 0
                                    ? LeaveBy.journeyProgress
                                    : LeaveBy.slackDrainFraction)
                                height: parent.height
                                radius: 4
                                color: LeaveBy.borderColor
                            }
                        }
                        Text {
                            text: LeaveBy.slackLine
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }
                    }

                    // Primary Action Button
                    Rectangle {
                        objectName: "leaveByPrimaryAction"
                        width: parent.width
                        height: Math.max(42, Math.ceil(Theme.sp(38)))
                        radius: Skin.radiusCard
                        color: LeaveBy.borderColor

                        Text {
                            anchors.centerIn: parent
                            text: LeaveBy.primaryAction
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(14)
                            font.weight: Font.Bold
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: LeaveBy.triggerPrimaryAction()
                        }
                    }
                }
            }

            // Group Positions Section
            Rectangle {
                x: Theme.leaveByCardInset
                width: parent.width - 2 * Theme.leaveByCardInset
                height: groupCol.implicitHeight + 24
                visible: LeaveBy.hasGroup
                radius: Skin.radiusCard
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Column {
                    id: groupCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 14
                    spacing: 6

                    Text {
                        text: LeaveBy.groupTitle
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.weight: Font.Bold
                        font.letterSpacing: 1.0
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
                            topPadding: 4
                            bottomPadding: 4
                            Rectangle {
                                width: 8
                                height: 8
                                radius: 4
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

            // Group Share Action Row (hidden on read-only desktop without camera or demo override)
            Column {
                id: shareCol
                x: Theme.leaveByCardInset
                width: parent.width - 2 * Theme.leaveByCardInset
                visible: LeaveBy.hasLeaveBy && (Platform.hasCamera || LeaveBy.hasDemoOverride)
                spacing: 6

                component ShareSlot: Rectangle {
                    id: slot
                    property alias label: caption.text
                    property string verb

                    width: (shareCol.width - 24) / 4
                    height: 32
                    radius: Skin.radiusCard
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: caption
                        anchors.centerIn: parent
                        width: slot.width - 6
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(10)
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

            // Port Agent Standby Card
            Rectangle {
                x: Theme.leaveByCardInset
                width: parent.width - 2 * Theme.leaveByCardInset
                height: standCol.implicitHeight + 20
                visible: LeaveBy.portAgent !== ""
                radius: Skin.radiusCard
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Column {
                    id: standCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 12
                    spacing: 2

                    Text {
                        text: LeaveBy.standbyTitle
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.weight: Font.Bold
                    }
                    Text {
                        text: LeaveBy.standbyMeta
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                    }
                    Text {
                        text: LeaveBy.portAgent
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.DemiBold
                    }
                }
            }

            Item { width: parent.width; height: 16 }
        }
    }
}
