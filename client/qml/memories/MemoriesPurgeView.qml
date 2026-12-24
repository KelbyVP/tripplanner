pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories

Item {
    id: purgeView
    objectName: "memoriesPurgeView"

    readonly property real columnWidth: Math.min(width, Theme.contentMaxWidth)
    readonly property real columnX: Math.round((width - columnWidth) / 2)

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: purgeCol.implicitHeight + Theme.pageInset * 2
        clip: true

        Column {
            id: purgeCol
            x: purgeView.columnX + Theme.pageInset
            y: 12
            width: purgeView.columnWidth - Theme.pageInset * 2
            spacing: 10

            Rectangle {
                objectName: "unbackedWarningCard"
                visible: Memories.unbackedScopeWarningLine.length > 0
                width: parent.width
                height: warnCol.implicitHeight + 20
                radius: 6
                color: Skin.stampFill
                border.color: Skin.penRed
                border.width: 1

                Column {
                    id: warnCol
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 10
                    spacing: 8

                    Text {
                        objectName: "unbackedScopeWarning"
                        width: parent.width
                        text: Memories.unbackedScopeWarningLine
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        font.weight: Font.DemiBold
                        wrapMode: Text.Wrap
                    }

                    Rectangle {
                        width: parent.width
                        height: Math.max(38, Math.ceil(Theme.sp(28)))
                        radius: 6
                        color: Skin.actionButtonOn

                        Text {
                            anchors.centerIn: parent
                            text: Memories.connectDriveLabel
                            color: Skin.actionButtonOnText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(13)
                            font.weight: Font.DemiBold
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: Memories.connectDrive()
                        }
                    }
                }
            }

            Row {
                width: parent.width
                spacing: 8

                Rectangle {
                    objectName: "purgeTripPassBtn"
                    readonly property bool active: Memories.purgeDayFilter.length === 0
                    width: (parent.width - 8) / 2
                    height: Math.max(38, Math.ceil(Theme.sp(28)))
                    radius: 6
                    color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: Memories.purgeTripPassLabel
                        color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.bold: parent.active
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.runPurgePass("", false)
                    }
                }

                Rectangle {
                    objectName: "purgeDayPassBtn"
                    readonly property bool active: Memories.purgeDayFilter.length > 0
                    width: (parent.width - 8) / 2
                    height: Math.max(38, Math.ceil(Theme.sp(28)))
                    radius: 6
                    color: active ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: Memories.purgeDayPassLabel
                        color: parent.active ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.bold: parent.active
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.runPurgePass(Memories.journalDay, false)
                    }
                }
            }

            Text {
                objectName: "purgeSummaryText"
                visible: Memories.purgeSummaryLine.length > 0
                width: parent.width
                text: Memories.purgeSummaryLine
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
            }

            Rectangle {
                objectName: "purgeOverrideBtn"
                visible: Memories.purgeWithheld
                width: parent.width
                height: Math.max(38, Math.ceil(Theme.sp(28)))
                radius: 6
                color: Skin.tabChoiceOff
                border.color: Skin.penRed
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: Memories.purgeOverrideLabel
                    color: Skin.penRed
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                    font.weight: Font.DemiBold
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: Memories.runPurgePass(Memories.purgeDayFilter, true)
                }
            }

            Text {
                visible: !Memories.purgeWithheld && purgeList.count === 0
                text: Memories.purgeEmptyLine
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
            }

            ListView {
                id: purgeList
                objectName: "purgeCandidatesList"
                width: parent.width
                height: contentHeight
                interactive: false
                spacing: 8
                model: Memories.purgeCandidates
                delegate: Rectangle {
                    id: pRow
                    required property string id
                    required property string poster
                    required property string caption
                    required property string dayDate
                    required property string reasonLine
                    required property bool preselected
                    width: ListView.view.width
                    height: Math.max(66, Math.ceil(Theme.sp(50)))
                    radius: 6
                    color: pRow.preselected ? Skin.intownSelected : Skin.intownIdle
                    border.color: pRow.preselected ? Skin.intownSelectedEdge : Skin.intownIdleEdge
                    border.width: 1

                    Image {
                        id: pThumb
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        width: 48
                        height: 48
                        source: pRow.poster
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        visible: pRow.poster.length > 0
                    }

                    Column {
                        anchors.left: pThumb.visible ? pThumb.right : parent.left
                        anchors.leftMargin: 10
                        anchors.right: parent.right
                        anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 2

                        Text {
                            width: parent.width
                            text: pRow.caption
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(14)
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }

                        Text {
                            width: parent.width
                            text: pRow.reasonLine
                            color: Skin.penRed
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            elide: Text.ElideRight
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Memories.togglePurgeCandidate(pRow.id)
                    }
                }
            }

            Rectangle {
                objectName: "purgeExecuteBtn"
                visible: purgeList.count > 0
                width: parent.width
                height: Math.max(44, Math.ceil(Theme.sp(34)))
                radius: 6
                color: Skin.actionButtonOn

                Text {
                    anchors.centerIn: parent
                    text: Memories.purgeExecuteLabel
                    color: Skin.actionButtonOnText
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(15)
                    font.weight: Font.DemiBold
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: Memories.executePurge(false)
                }
            }
        }
    }
}
