pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

// Brief 19 PR 5. The proposed-share gallery (product-spec 10.7). Every string
// arrives finished from Screening; this file decides nothing, sorts nothing and
// counts nothing.
//
// The two groups are always both present, even when one is empty, because the
// shape of the page is the message: the app sorted the set, and it is showing
// the traveler both halves of what it did.
Item {
    id: screen
    objectName: "screeningScreen"
    readonly property bool showingEmpty: !Screening.hasItems
    // Brief 19 PR 6. The gallery is opened from Memories now, so there has to be
    // a way back to it. The shell owns where back goes; this page only says so.
    signal backRequested()

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    JournalGrain {
        anchors.fill: parent
    }

    // One flickable for the whole page, so nothing nests and nothing clips -
    // the shape TodayScreen.qml states. The two groups used to be fractions of
    // the page height with scrolling of their own, and the proposed group had
    // that scrolling switched off on top of being clipped, so from the sixth
    // proposed photograph on there was no gesture that could bring one into
    // view. On the one screen whose job is to show what the app is about to
    // share, part of the set could not be seen.
    Flickable {
        id: page
        objectName: "screeningPage"
        anchors.fill: parent
        clip: true
        contentWidth: width
        contentHeight: column.height + Theme.pageInset * 2
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: column
            x: Theme.pageInset
            y: Theme.pageInset
            width: page.width - Theme.pageInset * 2
            spacing: 10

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

            Text {
                objectName: "screeningTitle"
                width: parent.width
                text: Screening.pageTitle
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(22)
            }

            // The one place the app says it cannot classify. Said here, once, for
            // the whole set, so no row has to repeat it (K3, K7).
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

            Text {
                objectName: "screeningProposedTitle"
                width: parent.width
                text: Screening.proposedTitle
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(15)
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

            ListView {
                id: proposedList
                objectName: "screeningProposedList"
                width: parent.width
                // As tall as its rows, and never a flickable of its own: the
                // page above is the one scrolling surface.
                height: contentHeight
                interactive: false
                model: Screening.proposed
                boundsBehavior: Flickable.StopAtBounds

                delegate: Item {
                    id: proposedRow
                    required property string id
                    required property string caption
                    required property bool overridden

                    width: proposedList.width
                    height: Theme.diaryRowHeight

                    Text {
                        anchors.left: parent.left
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width - overriddenMark.width - undoAction.width - 24
                        text: proposedRow.caption
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(15)
                        elide: Text.ElideRight
                    }

                    // An overridden item says only that it was overridden. The
                    // reason it carried is not restated: 10.7 gives the app one
                    // turn, and it took it in the held-back group.
                    Text {
                        id: overriddenMark
                        anchors.right: undoAction.left
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        visible: proposedRow.overridden
                        text: Screening.overriddenLabel
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }

                    Text {
                        id: undoAction
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        visible: proposedRow.overridden
                        text: Screening.undoLabel
                        color: Skin.navy
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)

                        MouseArea {
                            anchors.fill: parent
                            onClicked: Screening.undoOverride(proposedRow.id)
                        }
                    }
                }
            }

            Text {
                objectName: "screeningHeldBackTitle"
                width: parent.width
                text: Screening.heldBackTitle
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(15)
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
                model: Screening.heldBack
                boundsBehavior: Flickable.StopAtBounds

                delegate: Item {
                    id: heldRow
                    required property string id
                    required property string caption
                    required property string reasonLine

                    width: heldBackList.width
                    height: Theme.diaryRowHeight + 18

                    Text {
                        id: heldCaption
                        width: parent.width - overrideAction.width - 12
                        text: heldRow.caption
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(15)
                        elide: Text.ElideRight
                    }

                    // The reason, stated once, beside the item it is about.
                    Text {
                        anchors.top: heldCaption.bottom
                        width: parent.width - overrideAction.width - 12
                        visible: heldRow.reasonLine.length > 0
                        text: heldRow.reasonLine
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        elide: Text.ElideRight
                    }

                    // One item, named, per tap. There is no control here that
                    // overrides a group, and no confirmation step in front of this
                    // one - the app has already said what it had to say.
                    Text {
                        id: overrideAction
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        text: Screening.overrideLabel
                        color: Skin.navy
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)

                        MouseArea {
                            anchors.fill: parent
                            onClicked: Screening.overrideHeldBack(heldRow.id)
                        }
                    }
                }
            }
        }
    }
}
