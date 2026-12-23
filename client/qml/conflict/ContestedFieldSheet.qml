pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

import TripPlanner.Skin

/// TDD 01 Phase 5 step 5.3, the client half of the contested-fields rule.
/// Side-by-side author versions, prev/next conflict queue navigation, and
/// traveler discussion thread. Dismissing via Esc marks the sheet hidden via
/// `dismiss()` while keeping unresolved conflicts reachable via `reopen()`.
Popup {
    id: sheet
    objectName: "contestedFieldSheet"
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    /// The ContestedSheetModel to paint.
    required property var model
    property int replyTick: 0

    width: Math.min(Overlay.overlay ? Overlay.overlay.width - 24 : 380, 420)
    height: Math.min(Overlay.overlay ? Overlay.overlay.height - 40 : 560, 560)
    padding: 16

    onClosed: {
        if (sheet.model && typeof sheet.model.dismiss === "function")
            sheet.model.dismiss()
    }

    Connections {
        target: sheet.model
        function onRepliesChanged() {
            sheet.replyTick += 1
        }
    }

    background: Rectangle {
        color: Skin.card
        border.color: Skin.rule
        border.width: 1
        radius: Skin.radiusCard
    }

    Overlay.modal: Rectangle {
        color: Skin.scrim
    }

    contentItem: Flickable {
        contentWidth: width
        contentHeight: column.implicitHeight + 12
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        Column {
            id: column
            width: parent.width
            spacing: 12

            RowLayout {
                width: parent.width
                spacing: 8

                Text {
                    text: qsTr("Values in conflict")
                    color: Skin.ink
                    font.family: Skin.fontSerif
                    font.pixelSize: Theme.sp(18)
                    font.bold: true
                    Layout.fillWidth: true
                }

                Rectangle {
                    objectName: "conflictPrevButton"
                    visible: sheet.model && sheet.model.conflictCount > 1
                    width: prevLabel.implicitWidth + 16
                    height: Math.max(30, Math.ceil(Theme.sp(24)))
                    radius: 4
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: prevLabel
                        anchors.centerIn: parent
                        text: qsTr("Prev")
                        color: Skin.navy
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: sheet.model.previousConflict()
                    }
                }

                Text {
                    visible: sheet.model && sheet.model.conflictCount > 1
                    text: sheet.model ? sheet.model.queuePositionLine : ""
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                }

                Rectangle {
                    objectName: "conflictNextButton"
                    visible: sheet.model && sheet.model.conflictCount > 1
                    width: nextLabel.implicitWidth + 16
                    height: Math.max(30, Math.ceil(Theme.sp(24)))
                    radius: 4
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: nextLabel
                        anchors.centerIn: parent
                        text: qsTr("Next")
                        color: Skin.navy
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: sheet.model.nextConflict()
                    }
                }
            }

            Text {
                visible: sheet.model && sheet.model.currentEntityLabel.length > 0
                width: parent.width
                text: sheet.model ? sheet.model.currentEntityLabel : ""
                color: Skin.navy
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            Text {
                width: parent.width
                text: qsTr("Pick a version to propose.")
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                wrapMode: Text.Wrap
            }

            Repeater {
                model: sheet.model ? sheet.model.contestedFields : []
                delegate: Rectangle {
                    id: fieldCard
                    required property string modelData

                    width: column.width
                    height: inner.implicitHeight + 20
                    color: Skin.kraft
                    border.color: Skin.warn
                    border.width: 1
                    radius: Skin.radiusCard * 0.5

                    Column {
                        id: inner
                        x: 10
                        y: 10
                        width: parent.width - 20
                        spacing: 8

                        Text {
                            width: parent.width
                            text: fieldCard.modelData
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(15)
                            font.bold: true
                        }

                        // Side-by-side author version cards.
                        Flow {
                            id: versionsFlow
                            width: parent.width
                            spacing: 8

                            Repeater {
                                model: sheet.model ? sheet.model.versions(fieldCard.modelData) : []
                                delegate: Rectangle {
                                    id: versionCard
                                    required property var modelData
                                    width: Math.max(136, Math.floor((versionsFlow.width - 8) / 2))
                                    height: versionCol.implicitHeight + 16
                                    radius: 6
                                    color: Skin.card
                                    border.color: Skin.rule
                                    border.width: 1

                                    Column {
                                        id: versionCol
                                        x: 8
                                        y: 8
                                        width: parent.width - 16
                                        spacing: 4

                                        Text {
                                            width: parent.width
                                            text: versionCard.modelData.by
                                            color: Skin.navy
                                            font.family: Skin.fontSans
                                            font.pixelSize: Theme.sp(12)
                                            font.weight: Font.DemiBold
                                            elide: Text.ElideRight
                                        }

                                        Text {
                                            width: parent.width
                                            text: versionCard.modelData.at
                                            color: Skin.muted
                                            font.family: Skin.fontSans
                                            font.pixelSize: Theme.sp(11)
                                            elide: Text.ElideRight
                                        }

                                        Text {
                                            width: parent.width
                                            text: "" + versionCard.modelData.value
                                            color: Skin.ink
                                            font.family: Skin.fontSans
                                            font.pixelSize: Theme.sp(13)
                                            wrapMode: Text.WordWrap
                                        }

                                        Rectangle {
                                            width: parent.width
                                            height: Math.max(32, Math.ceil(Theme.sp(26)))
                                            radius: 4
                                            color: Skin.navy

                                            Text {
                                                anchors.centerIn: parent
                                                text: qsTr("Propose")
                                                color: Skin.frame
                                                font.family: Skin.fontSans
                                                font.pixelSize: Theme.sp(12)
                                                font.weight: Font.DemiBold
                                            }

                                            MouseArea {
                                                anchors.fill: parent
                                                onClicked: sheet.model.propose(
                                                               versionCard.modelData.field,
                                                               versionCard.modelData.value)
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        // Discussion thread for this contested field.
                        Column {
                            width: parent.width
                            spacing: 4

                            Repeater {
                                model: {
                                    void(sheet.replyTick)
                                    return sheet.model
                                        ? sheet.model.replies(fieldCard.modelData) : []
                                }
                                delegate: Rectangle {
                                    id: replyItem
                                    required property var modelData
                                    width: inner.width
                                    height: replyText.implicitHeight + 10
                                    radius: 4
                                    color: Skin.card

                                    Text {
                                        id: replyText
                                        x: 8
                                        y: 5
                                        width: parent.width - 16
                                        text: replyItem.modelData.by + ": " + replyItem.modelData.text
                                        color: Skin.ink
                                        font.family: Skin.fontSans
                                        font.pixelSize: Theme.sp(12)
                                        wrapMode: Text.WordWrap
                                    }
                                }
                            }

                            RowLayout {
                                width: parent.width
                                spacing: 6

                                TextField {
                                    id: replyInput
                                    objectName: "conflictReplyField"
                                    Layout.fillWidth: true
                                    placeholderText: qsTr("Add note")
                                    font.family: Skin.fontSans
                                    font.pixelSize: Theme.sp(12)
                                }

                                Rectangle {
                                    objectName: "conflictReplySend"
                                    width: replySendText.implicitWidth + 16
                                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                                    radius: 4
                                    color: Skin.navy

                                    Text {
                                        id: replySendText
                                        anchors.centerIn: parent
                                        text: qsTr("Send")
                                        color: Skin.frame
                                        font.family: Skin.fontSans
                                        font.pixelSize: Theme.sp(12)
                                        font.weight: Font.DemiBold
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: {
                                            if (sheet.model && replyInput.text.trim().length > 0) {
                                                sheet.model.addReply(fieldCard.modelData,
                                                                     "",
                                                                     replyInput.text)
                                                replyInput.text = ""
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
    }
}
