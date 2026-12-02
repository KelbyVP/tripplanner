pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls

import TripPlanner.Skin

/// TDD 01 Phase 5 step 5.3, the client half of the contested-fields rule.
///
/// The side-by-side sheet for one synced row's contested fields. It is handed a
/// ready `ContestedSheetModel` (whose `load` a screen has already fed the row
/// and its conflict rows) and paints each contested field with the contesting
/// versions side by side - who entered what and when. A tap proposes one
/// version through the ordinary sync push; it never resolves anything itself,
/// because clearing happens only when the server subtracts on a settling push.
/// A contested value is never shown as settled fact: the row's own value is not
/// offered here as "the answer".
Popup {
    id: sheet
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

    /// The model to paint. A screen that paints a synced row supplies one.
    required property var model

    width: 360
    height: Math.min(520, bodyHeight)

    // The popup's own contentHeight stays the control's. This is the column.
    property int bodyHeight: column.implicitHeight + 2 * column.anchors.margins

    background: Rectangle {
        color: Skin.card
        border.color: Skin.rule
        radius: Skin.radiusCard
    }

    Column {
        id: column
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 16
        spacing: 12

        Text {
            text: qsTr("Some values here are in conflict")
            color: Skin.ink
            font.pixelSize: Theme.sp(18)
            font.bold: true
        }
        Text {
            text: qsTr("Nothing is settled until you and the other travellers agree. "
                       + "Each version below is a proposal.")
            color: Skin.muted
            font.pixelSize: Theme.sp(13)
            wrapMode: Text.Wrap
        }

        Repeater {
            model: sheet.model ? sheet.model.contestedFields : []
            delegate: Rectangle {
                required property string modelData

                width: column.width
                height: inner.implicitHeight + 16
                color: Skin.kraft
                border.color: Skin.warn
                radius: Skin.radiusCard * 0.5

                Column {
                    id: inner
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: 8
                    spacing: 6

                    Text {
                        text: qsTr("“%1” is in conflict").arg(modelData)
                        color: Skin.ink
                        font.pixelSize: Theme.sp(15)
                        font.bold: true
                    }

                    Repeater {
                        model: sheet.model.versions(modelData)
                        delegate: Row {
                            required property var modelData

                            spacing: 8
                            Text {
                                text: qsTr("%1 · %2").arg(modelData.by, modelData.at)
                                color: Skin.muted
                                font.pixelSize: Theme.sp(12)
                            }
                            Text {
                                text: modelData.value
                                color: Skin.ink
                                font.pixelSize: Theme.sp(13)
                            }
                            Button {
                                text: qsTr("Propose")
                                onClicked: sheet.model.propose(modelData.field, modelData.value)
                            }
                        }
                    }
                }
            }
        }
    }
}
