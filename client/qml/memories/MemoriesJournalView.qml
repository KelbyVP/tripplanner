pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories

Item {
    id: journalView
    objectName: "memoriesJournalView"

    readonly property real columnWidth: Math.min(width, Theme.contentMaxWidth)
    readonly property real columnX: Math.round((width - columnWidth) / 2)

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: journalCol.implicitHeight + Theme.pageInset * 2
        clip: true

        Column {
            id: journalCol
            x: journalView.columnX + Theme.pageInset
            y: 12
            width: journalView.columnWidth - Theme.pageInset * 2
            spacing: 10

            Text {
                visible: Memories.journalDays.length === 0
                text: Memories.journalEmptyLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
            }

            ListView {
                objectName: "journalDaysList"
                width: parent.width
                height: Memories.journalDays.length > 0 ? Math.max(38, Math.ceil(Theme.sp(30))) : 0
                visible: Memories.journalDays.length > 0
                orientation: ListView.Horizontal
                spacing: 8
                clip: true
                model: Memories.journalDays
                delegate: Rectangle {
                    id: dayChip
                    required property string modelData
                    readonly property bool selected: dayChip.modelData === Memories.journalDay
                    width: Math.max(96, dayChipText.implicitWidth + 20)
                    height: ListView.view.height
                    radius: 18
                    color: selected ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: dayChipText
                        anchors.centerIn: parent
                        text: dayChip.modelData
                        color: dayChip.selected ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: dayChip.selected
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.selectJournalDay(dayChip.modelData)
                    }
                }
            }

            Text {
                visible: Memories.journalDayHeading.length > 0
                text: Memories.journalDayHeading
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(18)
                font.weight: Font.Bold
            }

            Rectangle {
                width: parent.width
                height: clockCol.implicitHeight + 20
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1
                visible: Memories.journalDay.length > 0

                Column {
                    id: clockCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 10
                    spacing: 8

                    Text {
                        width: parent.width
                        text: Memories.journalClockLine
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.weight: Font.DemiBold
                        wrapMode: Text.Wrap
                    }

                    Row {
                        width: parent.width
                        spacing: 8

                        Rectangle {
                            objectName: "clockAdjustMinus60"
                            width: (parent.width - 24) / 4
                            height: Math.max(34, Math.ceil(Theme.sp(26)))
                            radius: 6
                            color: Skin.tabChoiceOff
                            border.color: Skin.rule
                            border.width: 1
                            Text {
                                anchors.centerIn: parent
                                text: Memories.clockMinusHourLabel
                                color: Skin.tabChoiceOffText
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: Memories.adjustDayClockOffset(Memories.journalDay, -60)
                            }
                        }

                        Rectangle {
                            objectName: "clockAdjustMinus15"
                            width: (parent.width - 24) / 4
                            height: Math.max(34, Math.ceil(Theme.sp(26)))
                            radius: 6
                            color: Skin.tabChoiceOff
                            border.color: Skin.rule
                            border.width: 1
                            Text {
                                anchors.centerIn: parent
                                text: Memories.clockMinusQuarterLabel
                                color: Skin.tabChoiceOffText
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: Memories.adjustDayClockOffset(Memories.journalDay, -15)
                            }
                        }

                        Rectangle {
                            objectName: "clockAdjustPlus15"
                            width: (parent.width - 24) / 4
                            height: Math.max(34, Math.ceil(Theme.sp(26)))
                            radius: 6
                            color: Skin.tabChoiceOff
                            border.color: Skin.rule
                            border.width: 1
                            Text {
                                anchors.centerIn: parent
                                text: Memories.clockPlusQuarterLabel
                                color: Skin.tabChoiceOffText
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: Memories.adjustDayClockOffset(Memories.journalDay, 15)
                            }
                        }

                        Rectangle {
                            objectName: "clockAdjustPlus60"
                            width: (parent.width - 24) / 4
                            height: Math.max(34, Math.ceil(Theme.sp(26)))
                            radius: 6
                            color: Skin.tabChoiceOff
                            border.color: Skin.rule
                            border.width: 1
                            Text {
                                anchors.centerIn: parent
                                text: Memories.clockPlusHourLabel
                                color: Skin.tabChoiceOffText
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                            }
                            MouseArea {
                                anchors.fill: parent
                                onClicked: Memories.adjustDayClockOffset(Memories.journalDay, 60)
                            }
                        }
                    }
                }
            }

            Row {
                width: parent.width
                spacing: 8
                visible: Memories.journalDay.length > 0

                Rectangle {
                    objectName: "journalDraftButton"
                    width: (parent.width - 8) / 2
                    height: Math.max(40, Math.ceil(Theme.sp(30)))
                    radius: 6
                    color: Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: Memories.draftJournalLabel
                        color: Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            journalEditor.text = Memories.draftJournalForDay(Memories.journalDay)
                        }
                    }
                }

                Rectangle {
                    objectName: "journalSaveButton"
                    width: (parent.width - 8) / 2
                    height: Math.max(40, Math.ceil(Theme.sp(30)))
                    radius: 6
                    color: Skin.actionButtonOn

                    Text {
                        anchors.centerIn: parent
                        text: Memories.saveJournalLabel
                        color: Skin.actionButtonOnText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.saveJournalForDay(Memories.journalDay, journalEditor.text)
                    }
                }
            }

            Rectangle {
                width: parent.width
                height: Math.max(140, journalEditor.implicitHeight + 24)
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1
                visible: Memories.journalDay.length > 0

                TextEdit {
                    id: journalEditor
                    objectName: "journalTextEditor"
                    anchors.fill: parent
                    anchors.margins: 12
                    text: Memories.journalText
                    color: Skin.ink
                    font.family: Skin.fontSerif
                    font.pixelSize: Theme.sp(15)
                    wrapMode: TextEdit.Wrap
                }
            }

            Text {
                visible: Memories.journalStatusLine.length > 0
                text: Memories.journalStatusLine
                color: Skin.navy
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
                font.weight: Font.DemiBold
            }

            Text {
                visible: Memories.journalDay.length > 0
                text: Memories.occasionTagHeading
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                font.weight: Font.DemiBold
            }

            ListView {
                objectName: "journalCapturesList"
                width: parent.width
                height: contentHeight
                interactive: false
                spacing: 8
                model: Memories.journalCaptures
                delegate: Rectangle {
                    id: jRow
                    required property string id
                    required property string caption
                    required property string reasonLine
                    width: ListView.view.width
                    height: jRowCol.implicitHeight + 16
                    radius: 6
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Column {
                        id: jRowCol
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 8
                        spacing: 6

                        Text {
                            width: parent.width
                            text: jRow.caption
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(13)
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }

                        Flow {
                            width: parent.width
                            spacing: 6

                            Repeater {
                                model: Memories.journalOccasions
                                delegate: Rectangle {
                                    id: occChip
                                    required property var modelData
                                    readonly property string occId: occChip.modelData.id
                                    readonly property string occName: occChip.modelData.name
                                    readonly property bool linked: jRow.reasonLine === occId
                                    width: Math.max(64, occText.implicitWidth + 16)
                                    height: Math.max(30, Math.ceil(Theme.sp(22)))
                                    radius: 15
                                    color: linked ? Skin.tabChoiceOn : Skin.tabChoiceOff
                                    border.color: Skin.rule
                                    border.width: 1

                                    Text {
                                        id: occText
                                        anchors.centerIn: parent
                                        text: occChip.occName
                                        color: occChip.linked ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                                        font.family: Skin.fontSans
                                        font.pixelSize: Theme.sp(11)
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: Memories.attachMemoryToOccasion(
                                            jRow.id, occChip.linked ? "" : occChip.occId)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
