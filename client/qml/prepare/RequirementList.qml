pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin

Column {
        id: entryList
        property alias model: reqRows.model
        readonly property int count: reqRows.count
        property string firstRowDetails: ""
        spacing: 6

        Repeater {
            id: reqRows

            delegate: Rectangle {
                id: reqRow
                required property int index
                required property string country
                required property string status
                required property string chip
                required property string details

                objectName: "reqRow" + index
                width: entryList.width
                height: 40
                radius: 8
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Component.onCompleted: {
                    if (index === 0)
                        entryList.firstRowDetails = details
                }

                Text {
                    id: countryText
                    objectName: "reqCountry"
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - 150
                    text: reqRow.country
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }

                Text {
                    id: statusGlyph
                    objectName: "reqGlyph"
                    anchors.right: chipBox.left
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    // K4. Exempt stays quiet: the same calm glyph as valid,
                    // with the chip carrying the condition in words (K11).
                    text: reqRow.status === "action_needed" ? "⚠" : "✓"
                    color: Skin.ink
                    font.pixelSize: Theme.sp(14)
                }

                Rectangle {
                    id: chipBox
                    anchors.right: parent.right
                    anchors.rightMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    width: chipText.implicitWidth + 12
                    height: 22
                    radius: 11
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: chipText
                        objectName: "reqChip"
                        anchors.centerIn: parent
                        text: reqRow.chip
                        color: Skin.navy
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }
                }
            }
        }
    }
