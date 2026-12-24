pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import TripPlanner.Skin
import TripPlanner.Ports

// Every string arrives finished from the ViewModel.
Item {
    id: screen
    signal leaveByRequested()
    property bool hasLeaveBy: false
    property string leaveByLabel: ""
    property string leaveBy: ""
    property string leaveByMeta: ""
    readonly property alias bannerSlot: bannerSlotItem
    readonly property alias travelSlot: travelSlotItem
    readonly property bool dayEventOpen: dayEventSheet.visible
    readonly property alias eventSheet: dayEventSheet

    function createNewItem() {
        dayEventSheet.openNew()
        return true
    }

    function commitActiveEditor() {
        if (!dayEventSheet.visible)
            return false
        return dayEventSheet.commit()
    }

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
            readonly property real columnWidth: Math.min(flick.width, Theme.contentMaxWidth)
            x: Math.round((flick.width - columnWidth) / 2)
            width: columnWidth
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

            Row {
                id: headerChips
                anchors.left: journalHead.right
                anchors.leftMargin: 8
                anchors.verticalCenter: journalHead.verticalCenter
                spacing: 6
                visible: !Today.lookLock

                Rectangle {
                    id: skinCycleChip
                    objectName: "todaySkinChip"
                    width: skinChipText.implicitWidth + 14
                    height: Math.max(24, Math.ceil(Theme.sp(20)))
                    radius: 4
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: skinChipText
                        anchors.centerIn: parent
                        text: Today.skinChipLabel
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Skin.cycle()
                    }
                }

                Rectangle {
                    id: ashoreEmergencyChip
                    objectName: "todayEmergencyChip"
                    visible: Today.isLandDay
                    width: emergencyChipText.implicitWidth + 14
                    height: Math.max(24, Math.ceil(Theme.sp(20)))
                    radius: 4
                    color: Skin.card
                    border.color: Skin.penRed
                    border.width: 1

                    Text {
                        id: emergencyChipText
                        anchors.centerIn: parent
                        text: Today.emergencyLabel
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            PortEmergency.selectPort(Today.portName)
                            todayEmergencySheet.open()
                        }
                    }
                }
            }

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
                width: Math.min(Math.round(page.width * Theme.polaroidWidthRatio), 560)
            }

            Rectangle {
                id: diary
                x: Theme.pageMargin
                y: photoBlock.y + photoBlock.height + 6
                width: page.width - 2 * Theme.pageMargin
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
                    height: Today.hasAshoreRange
                        ? Math.max(Theme.diaryHeadWithAshore, Math.ceil(Theme.sp(48)))
                        : Math.max(34, Math.ceil(Theme.sp(24)))

                    MouseArea {
                        id: prevDayCue
                        objectName: "prevDayCue"
                        anchors.left: parent.left
                        anchors.top: parent.top
                        width: 24
                        height: 24
                        enabled: Today.canGoPrev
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
                    height: visible ? Math.max(28, Math.ceil(Theme.sp(24))) : 0

                    Row {
                        id: filterChips
                        spacing: 8
                        height: categoryFilters.label.length === 0
                            ? 0 : Math.max(28, Math.ceil(Theme.sp(24)))

                        Repeater {
                            objectName: "categoryChoiceRepeater"
                            model: Today.categoryChoices

                            delegate: Item {
                                id: chip
                                required property int index
                                required property string modelData
                                width: chipText.implicitWidth + 16
                                height: Math.max(28, Math.ceil(Theme.sp(24)))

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
        onEditRequested: dayEventSheet.openEdit()
    }

    DayEventSheet {
        id: dayEventSheet
    }

    PortEmergencySheet {
        id: todayEmergencySheet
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
