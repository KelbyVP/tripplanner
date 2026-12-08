pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin

Rectangle {
    id: root
    color: Skin.frameGround
    visible: opacity > 0
    opacity: Onboarding.isOnboarded ? 0.0 : 1.0

    Behavior on opacity {
        NumberAnimation { duration: 350; easing.type: Easing.InOutQuad }
    }

    // Capture all clicks so user cannot interact with shell behind
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        preventStealing: true
    }

    property bool showCodeInput: false

    Flickable {
        anchors.fill: parent
        contentWidth: width
        contentHeight: Math.max(height, contentColumn.implicitHeight + 60)
        clip: true

        ColumnLayout {
            id: contentColumn
            width: Math.min(parent.width - 40, 420)
            anchors.centerIn: parent
            spacing: 20

            Item {
                Layout.preferredHeight: 16
            }

            // App Brand Header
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
                    text: "Norwegian Escape & Journey"
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(15)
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

            // Prompt
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4

                Text {
                    text: "Who is using this phone?"
                    font.family: Skin.fontSerif
                    font.pixelSize: Theme.sp(22)
                    font.weight: Font.DemiBold
                    color: Skin.frameInk
                    horizontalAlignment: Text.AlignHCenter
                    Layout.fillWidth: true
                }

                Text {
                    text: "Tap your name to load your personalized itinerary and wardrobe"
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                    color: Skin.frameStatusInk
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }

            // 4 Traveler Cards Grid
            GridLayout {
                Layout.fillWidth: true
                columns: 2
                rowSpacing: 12
                columnSpacing: 12

                Repeater {
                    model: Onboarding.availableTravelers

                    delegate: Rectangle {
                        id: card
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.preferredHeight: 90
                        radius: 14
                        color: cardMouse.pressed ? Skin.shellSurround : Skin.shellSurroundPhone
                        border.color: cardMouse.containsMouse ? Skin.frameInk : Skin.shellEdge
                        border.width: cardMouse.containsMouse ? 2 : 1

                        Behavior on border.color {
                            ColorAnimation { duration: 150 }
                        }

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 4

                            Text {
                                text: card.modelData.name
                                font.family: Skin.fontSerif
                                font.pixelSize: Theme.sp(20)
                                font.weight: Font.Bold
                                color: Skin.frameInk
                                horizontalAlignment: Text.AlignHCenter
                                Layout.fillWidth: true
                            }

                            Text {
                                text: card.modelData.device
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(12)
                                color: Skin.frameStatusInk
                                horizontalAlignment: Text.AlignHCenter
                                Layout.fillWidth: true
                            }
                        }

                        MouseArea {
                            id: cardMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: {
                                Onboarding.selectTraveler(card.modelData.key)
                            }
                        }
                    }
                }
            }

            // Or Manual Invite Code Option
            Item {
                Layout.preferredHeight: 8
            }

            Text {
                text: root.showCodeInput ? "▲ Hide invite code" : "▼ Have a 4-word invite code?"
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                font.weight: Font.Medium
                color: Skin.frameInk
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.showCodeInput = !root.showCodeInput
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 10
                visible: root.showCodeInput

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 48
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

                Button {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 44
                    text: Onboarding.inFlight ? "Connecting..." : "Redeem Invite Code"
                    enabled: !Onboarding.inFlight && codeInput.text.trim().length > 0
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    font.weight: Font.SemiBold
                    onClicked: {
                        Onboarding.redeemCode(codeInput.text)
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
            }

            Item {
                Layout.preferredHeight: 16
            }
        }
    }
}
