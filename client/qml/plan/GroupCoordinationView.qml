pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Plan

Item {
    id: view
    objectName: "groupCoordinationView"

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
        contentHeight: mainCol.implicitHeight + Theme.sp(32)
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: mainCol
            width: Math.min(flick.width, Theme.contentMaxWidth) - 2 * Theme.pageInset
            anchors.horizontalCenter: parent.horizontalCenter
            y: Theme.sp(12)
            spacing: Theme.sp(14)

            // 1) Multi-cabin sleeping assignments
            Text {
                Layout.fillWidth: true
                text: Plan.groupCabinsTitle
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(18)
                font.weight: Font.Bold
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.sp(8)

                TextField {
                    id: cabinNumField
                    objectName: "groupCabinNumberInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.groupCabinPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: cabinDeckField
                    objectName: "groupCabinDeckInput"
                    Layout.preferredWidth: Math.max(76, Math.ceil(Theme.sp(72)))
                    placeholderText: Plan.groupDeckPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: cabinShipField
                    objectName: "groupCabinShipInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.groupShipPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.sp(8)

                TextField {
                    id: cabinTravelersField
                    objectName: "groupCabinTravelersInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.groupTravelersPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: cabinNotesField
                    objectName: "groupCabinNotesInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.groupNotesPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                Rectangle {
                    objectName: "groupAddCabinButton"
                    Layout.preferredWidth: addCabinText.implicitWidth + 20
                    Layout.preferredHeight: Math.max(34, Math.ceil(Theme.sp(30)))
                    radius: 4
                    color: Skin.navy

                    Text {
                        id: addCabinText
                        anchors.centerIn: parent
                        text: Plan.groupAddCabinLabel
                        color: Skin.frame
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            var saved = Plan.saveGroupCabin("",
                                                            cabinNumField.text,
                                                            cabinDeckField.text,
                                                            cabinShipField.text,
                                                            cabinTravelersField.text,
                                                            cabinNotesField.text)
                            if (saved.length > 0) {
                                cabinNumField.text = ""
                                cabinDeckField.text = ""
                                cabinTravelersField.text = ""
                                cabinNotesField.text = ""
                            }
                        }
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                visible: Plan.groupCabinsCount === 0
                text: Plan.groupEmptyCabinsLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                wrapMode: Text.WordWrap
            }

            ListView {
                id: cabinsList
                objectName: "groupCabinsList"
                visible: Plan.groupCabinsCount > 0
                Layout.fillWidth: true
                Layout.preferredHeight: contentHeight
                interactive: false
                spacing: Theme.sp(6)
                model: Plan.groupCabins

                delegate: Rectangle {
                    id: cabinRow
                    required property string cabinId
                    required property string summaryLine
                    required property string notes

                    width: cabinsList.width
                    height: Math.max(Theme.sp(46), cabinCol.implicitHeight + 14)
                    radius: 4
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Column {
                        id: cabinCol
                        anchors.left: parent.left
                        anchors.right: removeCabinTap.left
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: 10
                        spacing: 2

                        Text {
                            width: parent.width
                            text: cabinRow.summaryLine
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(13)
                            font.weight: Font.DemiBold
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            visible: cabinRow.notes.length > 0
                            text: cabinRow.notes
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            wrapMode: Text.WordWrap
                        }
                    }

                    Text {
                        id: removeCabinTap
                        anchors.right: parent.right
                        anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        text: Plan.deleteActionLabel
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.DemiBold

                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -4
                            onClicked: Plan.removeGroupCabin(cabinRow.cabinId)
                        }
                    }
                }
            }

            // 2) Offline meeting points & times
            Text {
                Layout.fillWidth: true
                Layout.topMargin: Theme.sp(6)
                text: Plan.groupMeetingsTitle
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(18)
                font.weight: Font.Bold
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.sp(8)

                TextField {
                    id: meetDayField
                    objectName: "groupMeetDayInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.groupDayPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: meetTimeField
                    objectName: "groupMeetTimeInput"
                    Layout.preferredWidth: Math.max(96, Math.ceil(Theme.sp(92)))
                    placeholderText: Plan.groupTimePlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.sp(8)

                TextField {
                    id: meetPlaceField
                    objectName: "groupMeetPlaceInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.groupPlacePlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: meetFallbackField
                    objectName: "groupMeetFallbackInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.groupFallbackPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                Rectangle {
                    objectName: "groupAddMeetingButton"
                    Layout.preferredWidth: addMeetText.implicitWidth + 20
                    Layout.preferredHeight: Math.max(34, Math.ceil(Theme.sp(30)))
                    radius: 4
                    color: Skin.navy

                    Text {
                        id: addMeetText
                        anchors.centerIn: parent
                        text: Plan.groupAddMeetingLabel
                        color: Skin.frame
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            var saved = Plan.saveMeetingPoint("",
                                                              meetDayField.text,
                                                              meetTimeField.text,
                                                              meetPlaceField.text,
                                                              meetFallbackField.text)
                            if (saved.length > 0) {
                                meetTimeField.text = ""
                                meetPlaceField.text = ""
                                meetFallbackField.text = ""
                            }
                        }
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                visible: Plan.meetingPointsCount === 0
                text: Plan.groupEmptyMeetingsLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                wrapMode: Text.WordWrap
            }

            ListView {
                id: meetingsList
                objectName: "groupMeetingsList"
                visible: Plan.meetingPointsCount > 0
                Layout.fillWidth: true
                Layout.preferredHeight: contentHeight
                interactive: false
                spacing: Theme.sp(6)
                model: Plan.meetingPoints

                delegate: Rectangle {
                    id: meetRow
                    required property string meetingId
                    required property string whenPlaceLine
                    required property string fallbackNote

                    width: meetingsList.width
                    height: Math.max(Theme.sp(46), meetCol.implicitHeight + 14)
                    radius: 4
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Column {
                        id: meetCol
                        anchors.left: parent.left
                        anchors.right: removeMeetTap.left
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: 10
                        spacing: 2

                        Text {
                            width: parent.width
                            text: meetRow.whenPlaceLine
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(13)
                            font.weight: Font.DemiBold
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            visible: meetRow.fallbackNote.length > 0
                            text: meetRow.fallbackNote
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            wrapMode: Text.WordWrap
                        }
                    }

                    Text {
                        id: removeMeetTap
                        anchors.right: parent.right
                        anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        text: Plan.deleteActionLabel
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.DemiBold

                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -4
                            onClicked: Plan.removeMeetingPoint(meetRow.meetingId)
                        }
                    }
                }
            }

            // 3) Excursion vote tally & split-party summary
            Text {
                Layout.fillWidth: true
                Layout.topMargin: Theme.sp(6)
                text: Plan.groupVotesTitle
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(18)
                font.weight: Font.Bold
                wrapMode: Text.WordWrap
            }

            Text {
                objectName: "groupSplitPartyOverview"
                Layout.fillWidth: true
                text: Plan.splitPartyOverview
                color: Skin.navy
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                font.weight: Font.DemiBold
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.sp(8)

                TextField {
                    id: voteDayField
                    objectName: "groupVoteDayInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.groupDayPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: voterField
                    objectName: "groupVoterInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.groupVoterPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: voteActivityField
                    objectName: "groupVoteActivityInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.groupActivityPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                Rectangle {
                    objectName: "groupRecordVoteButton"
                    Layout.preferredWidth: addVoteText.implicitWidth + 20
                    Layout.preferredHeight: Math.max(34, Math.ceil(Theme.sp(30)))
                    radius: 4
                    color: Skin.navy

                    Text {
                        id: addVoteText
                        anchors.centerIn: parent
                        text: Plan.groupAddVoteLabel
                        color: Skin.frame
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            var saved = Plan.recordGroupVote(voteDayField.text,
                                                             voterField.text,
                                                             voteActivityField.text,
                                                             1)
                            if (saved.length > 0)
                                voteActivityField.text = ""
                        }
                    }
                }
            }

            ListView {
                id: votesList
                objectName: "groupVotesList"
                visible: Plan.excursionTalliesCount > 0
                Layout.fillWidth: true
                Layout.preferredHeight: contentHeight
                interactive: false
                spacing: Theme.sp(6)
                model: Plan.excursionTallies

                delegate: Rectangle {
                    id: voteRow
                    required property string dayKey
                    required property string tallyLine
                    required property bool splitParty
                    required property string splitSummaryLine

                    width: votesList.width
                    height: Math.max(Theme.sp(56), voteCol.implicitHeight + 16)
                    radius: 4
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Column {
                        id: voteCol
                        anchors.fill: parent
                        anchors.margins: 10
                        spacing: 3

                        Text {
                            width: parent.width
                            text: voteRow.dayKey
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(13)
                            font.weight: Font.Bold
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: voteRow.tallyLine
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: voteRow.splitSummaryLine
                            color: voteRow.splitParty ? Skin.intownTooFar : Skin.intownFit
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            font.weight: Font.DemiBold
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }

            // 4) Shared party packing & task assignments
            Text {
                Layout.fillWidth: true
                Layout.topMargin: Theme.sp(6)
                text: Plan.groupTasksTitle
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(18)
                font.weight: Font.Bold
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.sp(8)

                TextField {
                    id: taskItemField
                    objectName: "groupTaskItemInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.groupTaskItemPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: taskAssignedField
                    objectName: "groupTaskAssignedInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.groupAssignedPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                Rectangle {
                    objectName: "groupAddTaskButton"
                    Layout.preferredWidth: addTaskText.implicitWidth + 20
                    Layout.preferredHeight: Math.max(34, Math.ceil(Theme.sp(30)))
                    radius: 4
                    color: Skin.navy

                    Text {
                        id: addTaskText
                        anchors.centerIn: parent
                        text: Plan.groupAddTaskLabel
                        color: Skin.frame
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            var saved = Plan.savePartyTask("",
                                                           taskItemField.text,
                                                           taskAssignedField.text)
                            if (saved.length > 0)
                                taskItemField.text = ""
                        }
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                visible: Plan.partyTasksCount === 0
                text: Plan.groupEmptyTasksLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                wrapMode: Text.WordWrap
            }

            ListView {
                id: tasksList
                objectName: "groupTasksList"
                visible: Plan.partyTasksCount > 0
                Layout.fillWidth: true
                Layout.preferredHeight: contentHeight
                interactive: false
                spacing: Theme.sp(6)
                model: Plan.partyTasks

                delegate: Rectangle {
                    id: taskRow
                    required property string taskId
                    required property bool done
                    required property string statusLabel
                    required property string taskLine

                    width: tasksList.width
                    height: Math.max(Theme.sp(44), taskLabel.implicitHeight + 16)
                    radius: 4
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Rectangle {
                        id: statusBtn
                        anchors.left: parent.left
                        anchors.leftMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        width: statusText.implicitWidth + 16
                        height: Math.max(28, Math.ceil(Theme.sp(24)))
                        radius: 4
                        color: taskRow.done ? Skin.actionButtonOn : Skin.actionButtonOff
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: statusText
                            anchors.centerIn: parent
                            text: taskRow.statusLabel
                            color: taskRow.done ? Skin.actionButtonOnText : Skin.actionButtonOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            font.weight: Font.DemiBold
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: Plan.togglePartyTask(taskRow.taskId)
                        }
                    }

                    Text {
                        id: taskLabel
                        anchors.left: statusBtn.right
                        anchors.right: removeTaskTap.left
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: 10
                        text: taskRow.taskLine
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        wrapMode: Text.WordWrap
                    }

                    Text {
                        id: removeTaskTap
                        anchors.right: parent.right
                        anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        text: Plan.deleteActionLabel
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.DemiBold

                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -4
                            onClicked: Plan.removePartyTask(taskRow.taskId)
                        }
                    }
                }
            }
        }
    }
}
