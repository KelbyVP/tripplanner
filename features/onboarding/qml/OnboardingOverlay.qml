pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin

Rectangle {
    id: root
    color: Skin.frameGround
    visible: opacity > 0
    opacity: (Onboarding.isOnboarded && !Onboarding.needsBackupDecision) ? 0.0 : 1.0

    Behavior on opacity {
        NumberAnimation { duration: 350; easing.type: Easing.InOutQuad }
    }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        preventStealing: true
    }

    property bool showServerField: false

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: Math.max(height, contentColumn.implicitHeight + 60)
        clip: true

        ColumnLayout {
            id: contentColumn
            width: Math.min(parent.width - 40, 420)
            anchors.centerIn: parent
            spacing: 18

            Item {
                Layout.preferredHeight: 12
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                Text {
                    text: "Are We There Yet"
                    font.family: Skin.fontSerif
                    font.pixelSize: Theme.sp(32)
                    font.weight: Font.Bold
                    color: Skin.frameInk
                    horizontalAlignment: Text.AlignHCenter
                    Layout.fillWidth: true
                }

                Text {
                    text: Onboarding.needsBackupDecision
                          ? "Step 2: Offsite Media Backup"
                          : "Private Trip Companion"
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    color: Skin.frameStatusInk
                    horizontalAlignment: Text.AlignHCenter
                    Layout.fillWidth: true
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: Skin.shellEdge
                opacity: 0.6
            }

            // Step 1: First-Run Invite Redemption
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 12
                visible: !Onboarding.needsBackupDecision

                Text {
                    text: "Enter your name and 4-word invite code"
                    font.family: Skin.fontSerif
                    font.pixelSize: Theme.sp(20)
                    font.weight: Font.DemiBold
                    color: Skin.frameInk
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Text {
                        text: "Traveler Name"
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.Medium
                        color: Skin.frameStatusInk
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 46
                        radius: 8
                        color: Skin.shellSurround
                        border.color: nameInput.activeFocus ? Skin.frameInk : Skin.shellEdge
                        border.width: 1

                        TextInput {
                            id: nameInput
                            anchors.fill: parent
                            anchors.margins: 10
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(14)
                            color: Skin.frameInk
                            verticalAlignment: TextInput.AlignVCenter
                            selectByMouse: true
                            onTextChanged: Onboarding.pendingName = text

                            Text {
                                anchors.fill: parent
                                verticalAlignment: Text.AlignVCenter
                                text: "Your first name"
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(14)
                                color: Skin.frameStatusInk
                                opacity: 0.5
                                visible: !nameInput.text && !nameInput.activeFocus
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4

                    Text {
                        text: "4-Word Invite Code"
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.Medium
                        color: Skin.frameStatusInk
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 46
                        radius: 8
                        color: Skin.shellSurround
                        border.color: codeInput.activeFocus ? Skin.frameInk : Skin.shellEdge
                        border.width: 1

                        TextInput {
                            id: codeInput
                            anchors.fill: parent
                            anchors.margins: 10
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(14)
                            color: Skin.frameInk
                            verticalAlignment: TextInput.AlignVCenter
                            selectByMouse: true

                            Text {
                                anchors.fill: parent
                                verticalAlignment: Text.AlignVCenter
                                text: "word1-word2-word3-word4"
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(14)
                                color: Skin.frameStatusInk
                                opacity: 0.5
                                visible: !codeInput.text && !codeInput.activeFocus
                            }
                        }
                    }
                }

                Rectangle {
                    id: redeemButton
                    readonly property bool ready: !Onboarding.inFlight && codeInput.text.trim().length > 0
                    Layout.fillWidth: true
                    Layout.preferredHeight: 46
                    radius: 8
                    color: ready ? Skin.actionButtonOn : Skin.actionButtonOff

                    Text {
                        anchors.centerIn: parent
                        text: Onboarding.inFlight ? "Connecting..." : "Redeem Invite Code"
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        font.weight: Font.DemiBold
                        color: redeemButton.ready ? Skin.actionButtonOnText : Skin.actionButtonOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        enabled: redeemButton.ready
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            Onboarding.redeemCode(
                                nameInput.text,
                                codeInput.text,
                                root.showServerField ? serverInput.text : ""
                            )
                        }
                    }
                }

                Text {
                    text: Onboarding.errorMessage
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    color: Skin.penRed
                    visible: text.length > 0
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    Layout.fillWidth: true
                }

                Text {
                    text: root.showServerField ? "Hide server address" : "Server address"
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    font.weight: Font.Medium
                    color: Skin.frameStatusInk
                    horizontalAlignment: Text.AlignHCenter
                    Layout.fillWidth: true

                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.showServerField = !root.showServerField
                    }
                }

                Rectangle {
                    visible: root.showServerField
                    Layout.fillWidth: true
                    Layout.preferredHeight: 42
                    radius: 8
                    color: Skin.shellSurround
                    border.color: serverInput.activeFocus ? Skin.frameInk : Skin.shellEdge
                    border.width: 1

                    TextInput {
                        id: serverInput
                        anchors.fill: parent
                        anchors.margins: 10
                        text: Onboarding.serverUrl
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        color: Skin.frameInk
                        verticalAlignment: TextInput.AlignVCenter
                        selectByMouse: true
                        onEditingFinished: Onboarding.serverUrl = text
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 1
                    Layout.topMargin: 4
                    color: Skin.shellEdge
                    opacity: 0.4
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 40
                    radius: 8
                    color: Skin.shellSurroundPhone
                    border.color: Skin.shellEdge
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: "Explore offline sample trip"
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.weight: Font.Medium
                        color: Skin.frameInk
                    }

                    MouseArea {
                        anchors.fill: parent
                        enabled: !Onboarding.inFlight
                        cursorShape: Qt.PointingHandCursor
                        onClicked: Onboarding.exploreOfflineSampleTrip(nameInput.text)
                    }
                }
            }

            // Step 2: Post-Redemption Google Drive Backup Offer (app-spec 3.5)
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 14
                visible: Onboarding.needsBackupDecision

                Text {
                    text: "Back up photos, videos, and voice notes from this trip to your own Google Drive."
                    font.family: Skin.fontSerif
                    font.pixelSize: Theme.sp(18)
                    font.weight: Font.Medium
                    color: Skin.frameInk
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                Text {
                    text: "Declining leaves no offsite copy; your media stays on this device."
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                    color: Skin.frameStatusInk
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }

                Text {
                    text: Onboarding.backupStatusMessage
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    color: Skin.penRed
                    visible: text.length > 0
                    wrapMode: Text.WordWrap
                    horizontalAlignment: Text.AlignHCenter
                    Layout.fillWidth: true
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 46
                    radius: 8
                    color: Onboarding.backupInFlight ? Skin.actionButtonOff : Skin.actionButtonOn

                    Text {
                        anchors.centerIn: parent
                        text: Onboarding.backupInFlight ? "Opening Google Drive..." : "Connect Google Drive"
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        font.weight: Font.DemiBold
                        color: Onboarding.backupInFlight ? Skin.actionButtonOffText : Skin.actionButtonOnText
                    }

                    MouseArea {
                        anchors.fill: parent
                        enabled: !Onboarding.backupInFlight
                        cursorShape: Qt.PointingHandCursor
                        onClicked: Onboarding.connectGoogleDrive()
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 42
                    radius: 8
                    color: Skin.shellSurroundPhone
                    border.color: Skin.shellEdge
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: "Not now"
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        font.weight: Font.Medium
                        color: Skin.frameInk
                    }

                    MouseArea {
                        anchors.fill: parent
                        enabled: !Onboarding.backupInFlight
                        cursorShape: Qt.PointingHandCursor
                        onClicked: Onboarding.declineGoogleDrive()
                    }
                }
            }

            Item {
                Layout.preferredHeight: 16
            }
        }
    }
}
