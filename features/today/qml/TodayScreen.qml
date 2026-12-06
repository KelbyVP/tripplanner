pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import TripPlanner.Skin

// Every string arrives finished from the ViewModel.
Item {
    id: screen
    signal leaveByRequested()
    // App shell binds these from LeaveBy. TodayScreen does not import that
    // Feature singleton.
    property bool hasLeaveBy: false
    property string leaveByLabel: ""
    property string leaveBy: ""
    property string leaveByMeta: ""
    // AppFrame reparents ReviewBanner here so the banner sits on Today, never
    // as an overlay sibling that covers journalLine / leaveByCue.
    readonly property alias bannerSlot: bannerSlotItem
    readonly property alias travelSlot: travelSlotItem

    Item {
        width: 0
        height: 0
        Component.onCompleted: Skin.markStartup("today_screen")
    }

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    JournalGrain {
        anchors.fill: parent
    }

    // Capture is a phone capability (app-spec 3.3), not a narrow layout: a
    // 400 dp desktop window is compact and still has no camera.
    Loader {
        id: captureBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        active: Platform.hasCamera
        sourceComponent: CaptureBar { }
    }

    Item {
        id: bannerSlotItem
        objectName: "todayBannerSlot"
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 0
        onChildrenChanged: {
            if (bannerSlotItem.children.length > 0)
                bannerSlotItem.height = Qt.binding(function() {
                    return bannerSlotItem.children[0].height
                })
            else
                bannerSlotItem.height = 0
        }
    }

    // One flickable for the whole page, so nothing nests and nothing clips.
    Flickable {
        id: flick
        anchors.top: bannerSlotItem.bottom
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
                objectName: "journalLine"
                x: Theme.pageInset
                y: 16
                text: Today.journalLine
                color: Skin.navy
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(17)
            }

            // app-spec 5.2 sync strip: a glyph at the trailing edge, absent when
            // the day is live. The ViewModel composes it; this reads it.
            Text {
                id: syncChip
                objectName: "syncChip"
                anchors.right: screen.hasLeaveBy ? leaveByCue.left : parent.right
                anchors.rightMargin: screen.hasLeaveBy ? 8 : Theme.pageInset
                anchors.baseline: journalHead.baseline
                text: Today.syncChip
                visible: Today.syncChip.length > 0
                color: Skin.penRed
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)

                MouseArea {
                    id: syncChipArea
                    anchors.fill: parent
                    hoverEnabled: true
                    ToolTip.visible: containsMouse || pressed
            ToolTip.text: Today.syncFault === Today.FailedSyncFault
                ? qsTr("Sync failed: Unable to reach server. Showing cached data.")
                : (Today.syncFault === Today.OfflineSyncFault
                    ? qsTr("Offline: Showing cached data.")
                    : Today.syncChip)
                    ToolTip.delay: 300
                }
            }

            MouseArea {
                id: liveDayCue
                objectName: "liveDayCue"
                anchors.fill: journalHead
                onClicked: Today.selectLiveDay()
            }

            MouseArea {
                id: leaveByCue
                objectName: "leaveByCue"
                anchors.right: parent.right
                anchors.rightMargin: Theme.cueInset
                y: 16
                width: cueRow.width
                height: Math.max(cueRow.height, 22)
                visible: screen.hasLeaveBy
                preventStealing: true
                onClicked: screen.leaveByRequested()

                Row {
                    id: cueRow
                    spacing: 8
                    Text {
                        text: screen.leaveByLabel
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(10)
                        font.weight: Font.DemiBold
                        font.letterSpacing: 1.0
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        text: screen.leaveBy
                        color: Skin.penRed
                        font.family: Skin.fontSerif
                        font.pixelSize: Theme.sp(16)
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
                    objectName: "diaryHead"
                    x: 16
                    y: 14
                    width: diary.width - 32
                    // Date and chevrons on one row, ashore on the next,
                    // so a long weekday never paints over the call window.
                    height: Today.hasAshoreRange ? Theme.diaryHeadWithAshore
                                                : Theme.diaryHeadDateOnly

                    MouseArea {
                        id: prevDayCue
                        objectName: "prevDayCue"
                        anchors.left: parent.left
                        anchors.top: parent.top
                        width: 24
                        height: 24
                        enabled: Today.canGoPrev
                        // Voyage ends stay drawn so the hit area does not jump.
                        opacity: enabled ? 1.0 : 0.28
                        onClicked: Today.selectPrevDay()

                        DayChevron {
                            anchors.centerIn: parent
                            pointLeft: true
                        }
                    }
                    Text {
                        id: dateText
                        objectName: "dateLabel"
                        anchors.left: prevDayCue.right
                        anchors.leftMargin: 2
                        anchors.right: nextDayCue.left
                        anchors.rightMargin: 2
                        anchors.verticalCenter: prevDayCue.verticalCenter
                        text: Today.dateLabel
                        color: Skin.ink
                        font.family: Skin.fontSerif
                        font.pixelSize: Theme.sp(20)
                        font.weight: Font.Bold
                        elide: Text.ElideRight
                    }
                    Text {
                        anchors.left: dateText.left
                        anchors.top: dateText.bottom
                        visible: text !== ""
                        text: Today.clockChangeAdvisory
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }
                    MouseArea {
                        id: nextDayCue
                        objectName: "nextDayCue"
                        anchors.right: parent.right
                        anchors.top: parent.top
                        width: 24
                        height: 24
                        enabled: Today.canGoNext
                        opacity: enabled ? 1.0 : 0.28
                        onClicked: Today.selectNextDay()

                        DayChevron {
                            anchors.centerIn: parent
                            pointLeft: false
                        }
                    }
                    Text {
                        id: ashoreText
                        objectName: "ashoreRange"
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 4
                        text: Today.ashoreRange
                        color: Skin.muted
                        font.family: Skin.fontSerif
                        font.pixelSize: Theme.sp(14)
                        visible: Today.hasAshoreRange
                    }
                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: 1
                        color: Skin.rule
                    }
                }

                Item {
                    id: categoryFilters
                    objectName: "categoryFilters"
                    property string label: Today.activeCategory
                    visible: !Today.lookLock && Today.categoryChoices.length > 1
                    x: 16
                    y: diaryHead.y + diaryHead.height + (visible ? 8 : 0)
                    width: diary.width - 32
                    height: visible ? 28 : 0

                    Row {
                        id: filterChips
                        spacing: 8
                        height: categoryFilters.label.length === 0 ? 0 : 28

                        Repeater {
                            objectName: "categoryChoiceRepeater"
                            model: Today.categoryChoices

                            delegate: Item {
                                id: chip
                                required property int index
                                required property string modelData
                                width: chipText.implicitWidth + 16
                                height: 28

                                Rectangle {
                                    anchors.fill: parent
                                    radius: 4
                                    color: Skin.navy
                                    visible: chip.modelData === Today.activeCategory
                                }
                                Text {
                                    id: chipText
                                    anchors.centerIn: parent
                                    text: Today.categoryChoices[chip.index]
                                    color: chip.modelData === Today.activeCategory
                                           ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                                    font.family: Skin.fontSans
                                    font.pixelSize: Theme.sp(12)
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: Today.activeCategory = chip.modelData
                                }
                            }
                        }
                    }
                }

                Item {
                    id: travelSlotItem
                    x: 14
                    y: categoryFilters.y + categoryFilters.height + 8
                    width: diary.width - 28
                    height: childrenRect.height
                }

                Column {
                    id: entries
                    x: 0
                    y: travelSlotItem.y + travelSlotItem.height + 6
                    width: diary.width
                    spacing: 0

                    Repeater {
                        objectName: "occasionsList"
                        model: Today.occasions

                        delegate: DiaryEntry {
                            width: entries.width
                            leaveByNote: (critical && screen.hasLeaveBy && screen.leaveBy.length > 0)
                                ? (screen.leaveByLabel + " " + screen.leaveBy)
                                : ""
                            onActivated: {
                                if (critical && screen.hasLeaveBy) {
                                    screen.leaveByRequested()
                                } else {
                                    Today.selectedOccasion = index
                                    detailSheet.openFrom(this)
                                }
                            }
                        }
                    }

                    Item {
                        width: entries.width
                        height: Theme.sp(44)
                        Text {
                            anchors.centerIn: parent
                            text: Today.addEventLabel
                            color: Skin.navy
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(14)
                        }
                        MouseArea {
                            objectName: "todayAddEvent"
                            anchors.fill: parent
                            onClicked: dayEventSheet.openNew()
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

    DayEventSheet {
        id: dayEventSheet
    }

    component DayChevron: Item {
        property bool pointLeft: false
        width: 10
        height: 14

        Rectangle {
            width: 8
            height: 1.6
            radius: 0.8
            color: Skin.ink
            rotation: pointLeft ? -40 : 40
            x: 1
            y: 3.2
        }
        Rectangle {
            width: 8
            height: 1.6
            radius: 0.8
            color: Skin.ink
            rotation: pointLeft ? 40 : -40
            x: 1
            y: 8.8
        }
    }
}
