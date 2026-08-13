pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner

// Every string arrives finished from the ViewModel.
Item {
    id: screen
    signal leaveByRequested()

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    JournalGrain {
        anchors.fill: parent
    }

    // Capture is a phone control. Theme.phoneChrome is the one predicate.
    Loader {
        id: captureBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        active: Theme.phoneChrome
        sourceComponent: CaptureBar { }
    }

    // One flickable for the whole page, so nothing nests and nothing clips.
    Flickable {
        id: flick
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: captureBar.top
        clip: true
        contentWidth: width
        contentHeight: page.height
        boundsBehavior: Flickable.StopAtBounds
        interactive: !detailSheet.visible

        Item {
            id: page
            width: flick.width
            height: diary.y + diary.height + 10

            Text {
                id: journalHead
                x: Theme.pageInset
                y: 16
                text: Today.journalLine
                color: Skin.navy
                font.family: Skin.fontSerif
                font.pixelSize: 17
            }

            MouseArea {
                id: leaveByCue
                objectName: "leaveByCue"
                anchors.right: parent.right
                anchors.rightMargin: Theme.cueInset
                y: 16
                width: cueRow.width
                height: Math.max(cueRow.height, 22)
                preventStealing: true
                onClicked: screen.leaveByRequested()

                Row {
                    id: cueRow
                    spacing: 8
                    Text {
                        text: LeaveBy.leaveByLabel
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: 10
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.0
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        text: LeaveBy.leaveBy
                        color: Skin.penRed
                        font.family: Skin.fontSerif
                        font.pixelSize: 16
                        font.weight: Font.Bold
                    }
                }
            }

            JournalPhoto {
                id: photoBlock
                anchors.horizontalCenter: parent.horizontalCenter
                y: journalHead.y + journalHead.height + 12
                width: Math.round(page.width * Theme.polaroidWidthRatio)
            }

            Rectangle {
                id: diary
                x: Theme.pageMargin
                y: photoBlock.y + photoBlock.height + 6
                width: page.width - 2 * Theme.pageMargin
                // The sheet runs to the foot of the page when the day is short,
                // so the diary always reads as one page and not as a card.
                height: Math.max(entries.y + entries.height + 6,
                                 flick.height - diary.y - 10)
                color: Skin.card
                radius: 3

                Item {
                    id: diaryHead
                    x: 16
                    y: 14
                    width: diary.width - 32
                    height: 34

                    Text {
                        anchors.left: parent.left
                        text: Today.dateLabel
                        color: Skin.ink
                        font.family: Skin.fontSerif
                        font.pixelSize: 20
                        font.weight: Font.Bold
                    }
                    Text {
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 4
                        text: Today.ashoreRange
                        color: Skin.muted
                        font.family: Skin.fontSerif
                        font.pixelSize: 14
                    }
                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 1
                        color: Skin.rule
                    }
                }

                Column {
                    id: entries
                    x: 0
                    y: diaryHead.y + diaryHead.height
                    width: diary.width
                    spacing: 0

                    Repeater {
                        model: Today.occasions

                        delegate: DiaryEntry {
                            width: entries.width
                            onActivated: {
                                Today.selectedOccasion = index
                                detailSheet.openFrom(this)
                            }
                        }
                    }
                }
            }
        }
    }

    OccasionSheet {
        id: detailSheet
        page: screen
    }
}
