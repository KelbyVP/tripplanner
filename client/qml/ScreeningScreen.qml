pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

// Brief 19 PR 5 / PR 6. The proposed-share gallery (product-spec 10.7). Every
// string arrives finished from Screening; this file decides nothing, sorts
// nothing and counts nothing.
Item {
    id: screen
    objectName: "screeningScreen"
    readonly property bool showingEmpty: !Screening.hasItems
    // 0 = both sections, 1 = Proposed focus, 2 = Held back focus
    property int activeTab: 0
    signal backRequested()

    focus: true
    Keys.onEscapePressed: screen.backRequested()

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    JournalGrain {
        anchors.fill: parent
    }

    Flickable {
        id: page
        objectName: "screeningPage"
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: approveFooter.visible ? approveFooter.top : parent.bottom
        clip: true
        contentWidth: width
        contentHeight: column.height + Theme.pageInset * 2
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: column
            readonly property real colWidth: Math.min(page.width, Theme.contentMaxWidth) - Theme.pageInset * 2
            x: Math.round((page.width - colWidth) / 2)
            y: Theme.pageInset
            width: colWidth
            spacing: 12

            Text {
                objectName: "screeningBack"
                text: Screening.backLabel
                color: Skin.navy
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
                font.weight: Font.DemiBold
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -8
                    onClicked: screen.backRequested()
                }
            }

            Column {
                width: parent.width
                spacing: 4

                Text {
                    objectName: "screeningTitle"
                    width: parent.width
                    text: Screening.pageTitle
                    color: Skin.ink
                    font.family: Skin.fontSerif
                    font.pixelSize: Theme.sp(22)
                }

                Text {
                    objectName: "screeningAudience"
                    width: parent.width
                    text: Screening.audienceLine
                    color: Skin.navy
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                    font.weight: Font.DemiBold
                }
            }

            // One-time assurance banner ("Nothing moves until you approve").
            Rectangle {
                id: firstNoticeCard
                objectName: "screeningFirstNotice"
                visible: Screening.showFirstNotice
                width: parent.width
                height: noticeRow.height + 20
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Item {
                    id: noticeRow
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: 12
                    height: Math.max(noticeText.implicitHeight, dismissChip.height)

                    Text {
                        id: noticeText
                        anchors.left: parent.left
                        anchors.right: dismissChip.left
                        anchors.rightMargin: 12
                        anchors.verticalCenter: parent.verticalCenter
                        wrapMode: Text.WordWrap
                        text: Screening.firstNoticeLine
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                    }

                    Rectangle {
                        id: dismissChip
                        objectName: "screeningDismissNotice"
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        width: dismissText.implicitWidth + 20
                        height: Math.max(30, Math.ceil(Theme.sp(24)))
                        radius: 4
                        color: Skin.navy

                        Text {
                            id: dismissText
                            anchors.centerIn: parent
                            text: Screening.dismissNoticeLabel
                            color: Skin.frame
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            font.weight: Font.DemiBold
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: Screening.dismissNotice()
                        }
                    }
                }
            }

            Text {
                objectName: "screeningNotReady"
                width: parent.width
                wrapMode: Text.WordWrap
                visible: !Screening.ready
                text: Screening.notReadyLine
                color: Skin.penRed
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
            }

            // Count tabs: Proposed (N) / Held back (M). Tapping an active tab
            // returns to showing both sections side by side.
            Row {
                objectName: "screeningTabs"
                width: parent.width
                spacing: 8

                Rectangle {
                    objectName: "screeningTabProposed"
                    width: proposedTabText.implicitWidth + 24
                    height: Math.max(34, Math.ceil(Theme.sp(28)))
                    radius: 4
                    color: screen.activeTab === 1 ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: proposedTabText
                        anchors.centerIn: parent
                        text: Screening.proposedTabLabel
                        color: screen.activeTab === 1 ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: screen.activeTab = (screen.activeTab === 1 ? 0 : 1)
                    }
                }

                Rectangle {
                    objectName: "screeningTabHeldBack"
                    width: heldTabText.implicitWidth + 24
                    height: Math.max(34, Math.ceil(Theme.sp(28)))
                    radius: 4
                    color: screen.activeTab === 2 ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: heldTabText
                        anchors.centerIn: parent
                        text: Screening.heldBackTabLabel
                        color: screen.activeTab === 2 ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: screen.activeTab = (screen.activeTab === 2 ? 0 : 2)
                    }
                }
            }

            // Inline flagged video timestamp frame preview card when jumped.
            Rectangle {
                id: flaggedPreviewCard
                objectName: "screeningFlaggedPreview"
                visible: Screening.previewItemId.length > 0 && Screening.previewPoster.length > 0
                width: parent.width
                height: Theme.sp(160)
                radius: 6
                color: Skin.card
                border.color: Skin.penRed
                border.width: 1
                clip: true

                Image {
                    anchors.fill: parent
                    anchors.margins: 4
                    source: Screening.previewPoster
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                }

                Rectangle {
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    anchors.margins: 8
                    width: previewClockText.implicitWidth + 16
                    height: Math.max(24, Math.ceil(Theme.sp(20)))
                    radius: 4
                    color: Skin.ink

                    Text {
                        id: previewClockText
                        anchors.centerIn: parent
                        text: Screening.previewTimeLine
                        color: Skin.kraft
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.weight: Font.DemiBold
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: Screening.closeFlaggedPreview()
                }
            }

            Column {
                width: parent.width
                spacing: 8
                visible: screen.activeTab === 0 || screen.activeTab === 1

                Text {
                    objectName: "screeningProposedTitle"
                    width: parent.width
                    text: Screening.proposedTitle
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(15)
                    font.weight: Font.DemiBold
                }

                Text {
                    objectName: "screeningProposedEmpty"
                    width: parent.width
                    visible: Screening.proposedCount === 0
                    text: Screening.proposedEmptyLine
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                GridView {
                    id: proposedList
                    objectName: "screeningProposedList"
                    readonly property int cols: Viewport.compact ? 2 : 3
                    width: parent.width
                    height: contentHeight
                    interactive: false
                    cellWidth: Math.max(128, Math.floor(width / cols))
                    cellHeight: Math.round((cellWidth - 20) * 0.72) + Math.ceil(Theme.sp(56)) + 16
                    model: Screening.proposed

                    delegate: Item {
                        id: proposedCell
                        required property string id
                        required property string kindLabel
                        required property string caption
                        required property string poster
                        required property bool overridden
                        required property bool shared

                        width: proposedList.cellWidth
                        height: proposedList.cellHeight

                        Rectangle {
                            id: proposedRow
                            anchors.fill: parent
                            anchors.margins: 4
                            radius: 6
                            color: Skin.card
                            border.color: proposedCell.shared
                                ? Skin.intownRankedEdge : Skin.intownIdleEdge
                            border.width: 1

                            Rectangle {
                                id: thumbBox
                                x: 6
                                y: 6
                                width: parent.width - 12
                                height: Math.round((parent.width - 12) * 0.72)
                                radius: 4
                                color: Skin.kraft
                                clip: true

                                Image {
                                    anchors.fill: parent
                                    visible: proposedCell.poster.length > 0
                                    source: proposedCell.poster
                                    fillMode: Image.PreserveAspectCrop
                                    asynchronous: true
                                }

                                Text {
                                    anchors.centerIn: parent
                                    visible: proposedCell.poster.length === 0
                                    text: proposedCell.kindLabel
                                    color: Skin.muted
                                    font.family: Skin.fontSans
                                    font.pixelSize: Theme.sp(12)
                                }
                            }

                            Column {
                                id: proposedMeta
                                x: 8
                                y: thumbBox.y + thumbBox.height + 6
                                width: parent.width - 16
                                spacing: 4

                                Text {
                                    width: parent.width
                                    text: proposedCell.caption
                                    color: Skin.ink
                                    font.family: Skin.fontSans
                                    font.pixelSize: Theme.sp(13)
                                    elide: Text.ElideRight
                                }

                                Row {
                                    spacing: 8
                                    visible: proposedCell.overridden || proposedCell.shared

                                    Text {
                                        visible: proposedCell.overridden
                                        text: Screening.overriddenLabel
                                        color: Skin.muted
                                        font.family: Skin.fontSans
                                        font.pixelSize: Theme.sp(11)
                                    }

                                    Text {
                                        visible: proposedCell.overridden
                                        text: Screening.undoLabel
                                        color: Skin.navy
                                        font.family: Skin.fontSans
                                        font.pixelSize: Theme.sp(12)
                                        font.weight: Font.DemiBold
                                        MouseArea {
                                            anchors.fill: parent
                                            anchors.margins: -4
                                            onClicked: Screening.undoOverride(proposedCell.id)
                                        }
                                    }

                                    Text {
                                        objectName: "screeningRevokeAction"
                                        visible: proposedCell.shared
                                        text: Screening.revokeLabel
                                        color: Skin.penRed
                                        font.family: Skin.fontSans
                                        font.pixelSize: Theme.sp(12)
                                        font.weight: Font.DemiBold
                                        MouseArea {
                                            anchors.fill: parent
                                            anchors.margins: -4
                                            onClicked: Screening.revokeShared(proposedCell.id)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Column {
                width: parent.width
                spacing: 8
                visible: screen.activeTab === 0 || screen.activeTab === 2

                Text {
                    objectName: "screeningHeldBackTitle"
                    width: parent.width
                    text: Screening.heldBackTitle
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(15)
                    font.weight: Font.DemiBold
                }

                Text {
                    objectName: "screeningHeldBackEmpty"
                    width: parent.width
                    visible: Screening.heldBackCount === 0
                    text: Screening.heldBackEmptyLine
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                ListView {
                    id: heldBackList
                    objectName: "screeningHeldBackList"
                    width: parent.width
                    height: contentHeight
                    interactive: false
                    spacing: 8
                    model: Screening.heldBack

                    delegate: Rectangle {
                        id: heldRow
                        required property string id
                        required property string kindLabel
                        required property string caption
                        required property string poster
                        required property string reasonLine
                        required property int flaggedMs
                        required property string flaggedTimeLabel

                        width: heldBackList.width
                        height: Math.max(Theme.sp(72), heldInfo.implicitHeight + 16)
                        radius: 6
                        color: Skin.card
                        border.color: Skin.rule
                        border.width: 1

                        Rectangle {
                            id: heldThumb
                            x: 8
                            anchors.verticalCenter: parent.verticalCenter
                            width: Theme.sp(56)
                            height: Theme.sp(56)
                            radius: 4
                            color: Skin.kraft
                            clip: true

                            Image {
                                anchors.fill: parent
                                visible: heldRow.poster.length > 0
                                source: heldRow.poster
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                            }

                            Text {
                                anchors.centerIn: parent
                                visible: heldRow.poster.length === 0
                                text: heldRow.kindLabel
                                color: Skin.muted
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(11)
                            }
                        }

                        Column {
                            id: heldInfo
                            anchors.left: heldThumb.right
                            anchors.leftMargin: 10
                            anchors.right: overrideAction.left
                            anchors.rightMargin: 10
                            anchors.verticalCenter: parent.verticalCenter
                            spacing: 3

                            Text {
                                width: parent.width
                                text: heldRow.caption
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(14)
                                elide: Text.ElideRight
                            }

                            Text {
                                width: parent.width
                                visible: heldRow.reasonLine.length > 0
                                text: heldRow.reasonLine
                                color: Skin.muted
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                                wrapMode: Text.WordWrap
                            }

                            Text {
                                objectName: "screeningFlaggedJump"
                                visible: heldRow.flaggedMs >= 0 && heldRow.flaggedTimeLabel.length > 0
                                text: heldRow.flaggedTimeLabel
                                color: Skin.penRed
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                                font.weight: Font.DemiBold
                                MouseArea {
                                    anchors.fill: parent
                                    anchors.margins: -4
                                    onClicked: Screening.jumpToFlaggedFrame(heldRow.id)
                                }
                            }
                        }

                        Text {
                            id: overrideAction
                            anchors.right: parent.right
                            anchors.rightMargin: 12
                            anchors.verticalCenter: parent.verticalCenter
                            text: Screening.overrideLabel
                            color: Skin.navy
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(13)
                            font.weight: Font.DemiBold

                            MouseArea {
                                anchors.fill: parent
                                anchors.margins: -6
                                onClicked: Screening.overrideHeldBack(heldRow.id)
                            }
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: approveFooter
        objectName: "screeningApproveFooter"
        visible: Screening.proposedCount > 0
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: Math.max(64, Math.ceil(Theme.sp(44)) + 20)
        color: Skin.card

        Rectangle {
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            height: 1
            color: Skin.rule
        }

        Rectangle {
            id: approveButton
            objectName: "screeningApproveButton"
            readonly property real maxW: Math.min(parent.width, Theme.contentMaxWidth) - Theme.pageInset * 2
            width: maxW
            height: Math.max(44, Math.ceil(Theme.sp(40)))
            anchors.centerIn: parent
            radius: 6
            color: Skin.navy

            Text {
                anchors.centerIn: parent
                text: Screening.approveLabel
                color: Skin.frame
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(15)
                font.weight: Font.DemiBold
            }

            MouseArea {
                anchors.fill: parent
                onClicked: Screening.approveProposed()
            }
        }
    }
}
