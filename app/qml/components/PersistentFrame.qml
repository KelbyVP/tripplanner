pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import TripPlanner.Skin

// app-spec 4.2, the top bar and the status strip. One component over every
// screen, so no screen composes trip identity or sync state of its own.
//
// Every string arrives finished from Chrome. This file decides where a value
// sits, never whether there is one: an absent trip line, an absent scope and a
// synced day each collapse to nothing here because Chrome already said so.
Column {
    id: bar
    objectName: "persistentFrame"

    Item {
        width: 0
        height: 0
        Component.onCompleted: Skin.markStartup("persistent_frame")
    }

    property bool dark: false
    // TDD 01 6.4.10, gap S6. These three were composed here from raw tokens,
    // which is the same split the step that drew this file set out to end, and
    // it is how the status strip came to paint penRed on navy - 1.00:1 in
    // Plain. The palette owns the pair now; this file only says which ground
    // it is on.
    readonly property color ink: bar.dark ? Skin.frameInkDark : Skin.frameInk
    readonly property color ground: bar.dark ? Skin.frameGroundDark : Skin.frameGround
    readonly property color statusInk: bar.dark ? Skin.frameStatusInkDark
                                                : Skin.frameStatusInk

    visible: Chrome.tripLine.length > 0 || Chrome.scopeLabel.length > 0
             || Chrome.badgeText.length > 0 || Chrome.statusVisible
             || Chrome.scopeConfirmationLine.length > 0

    Item {
        id: topBar
        width: bar.width
        height: visible ? Math.max(34, Math.ceil(Theme.sp(24))) : 0
        visible: Chrome.tripLine.length > 0 || Chrome.scopeLabel.length > 0
                 || Chrome.badgeText.length > 0

        Rectangle {
            anchors.fill: parent
            color: bar.ground
        }

        Text {
            id: tripLabel
            objectName: "frameTripLine"
            anchors.left: parent.left
            anchors.leftMargin: Theme.pageInset
            anchors.verticalCenter: parent.verticalCenter
            text: Chrome.tripLine
            color: bar.ink
            font.family: Skin.fontSerif
            font.pixelSize: Theme.sp(15)
            // app-spec 4.2. With exactly one trip this is plain text, because a
            // control that opens a list of one teaches that controls are
            // useless.
            MouseArea {
                objectName: "frameTripButton"
                anchors.fill: parent
                // Kelby 2026-09-22: always reachable create/select, even for one trip.
                enabled: Chrome.tripIsButton
                visible: Chrome.tripIsButton
                onClicked: TripGate.openSelect()
            }
        }

        Row {
            anchors.right: parent.right
            anchors.rightMargin: Theme.pageInset
            anchors.verticalCenter: parent.verticalCenter
            spacing: 10

            Rectangle {
                objectName: "frameScopeAccent"
                width: 8
                height: 8
                radius: 4
                anchors.verticalCenter: parent.verticalCenter
                visible: Chrome.scopeLabel.length > 0
                color: Chrome.scopeAccentColor
            }

            Text {
                objectName: "frameScopeChip"
                text: Chrome.scopeLabel
                visible: Chrome.scopeLabel.length > 0
                color: bar.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                MouseArea {
                    objectName: "frameScopeTap"
                    anchors.fill: parent
                    anchors.margins: -6
                    enabled: Chrome.hasScopeChoice && !Chrome.scopeLocked
                    onClicked: Chrome.cycleWriteScope()
                }
            }

            // The lock is drawn, not written, so no device can fall back to a
            // tofu box on a glyph that carries meaning (app-spec 2.6).
            Rectangle {
                objectName: "frameScopeLock"
                width: 8
                height: 10
                radius: 1
                anchors.verticalCenter: parent.verticalCenter
                visible: Chrome.scopeLocked
                color: bar.ink
            }

            Text {
                objectName: "frameBell"
                text: Chrome.badgeText
                visible: Chrome.badgeText.length > 0
                color: bar.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
                MouseArea {
                    objectName: "frameBellTap"
                    anchors.fill: parent
                    anchors.margins: -6
                    enabled: Contested.hasContest
                    onClicked: Contested.reopen()
                }
            }

            Text {
                objectName: "frameAbout"
                text: TripGate.settingsLabel
                color: bar.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                MouseArea {
                    objectName: "frameAboutTap"
                    anchors.fill: parent
                    anchors.margins: -6
                    onClicked: TripGate.openAbout()
                }
            }
        }

        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 1
            color: Skin.rule
        }
    }

    // app-spec 5.2. Present only when the state is not synced or a write scope was switched.
    Item {
        id: statusStrip
        objectName: "frameStatusStrip"
        width: bar.width
        height: visible ? Math.max(22, Math.ceil(Theme.sp(18))) : 0
        visible: Chrome.statusVisible || Chrome.scopeConfirmationLine.length > 0

        Rectangle {
            anchors.fill: parent
            color: bar.ground
        }

        Text {
            anchors.left: parent.left
            anchors.leftMargin: Theme.pageInset
            anchors.verticalCenter: parent.verticalCenter
            visible: Chrome.scopeConfirmationLine.length === 0
            text: Chrome.statusLine
            color: bar.statusInk
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
        }

        Text {
            anchors.left: parent.left
            anchors.leftMargin: Theme.pageInset
            anchors.verticalCenter: parent.verticalCenter
            visible: Chrome.scopeConfirmationLine.length > 0
            text: Chrome.scopeConfirmationLine
            color: bar.statusInk
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
        }

        MouseArea {
            id: statusMouseArea
            anchors.fill: parent
            hoverEnabled: true
            onClicked: {
                if (Contested.hasContest)
                    Contested.reopen()
            }
            ToolTip.visible: containsMouse || pressed
            ToolTip.text: Chrome.syncFault === Chrome.FailedSyncFault
                ? qsTr("Sync failed: Unable to reach server. Showing cached data.")
                : (Chrome.syncFault === Chrome.OfflineSyncFault
                    ? qsTr("Offline: Showing cached data.")
                    : (Chrome.scopeConfirmationLine.length > 0
                        ? Chrome.scopeConfirmationLine
                        : Chrome.statusLine))
            ToolTip.delay: 300
        }
    }
}
