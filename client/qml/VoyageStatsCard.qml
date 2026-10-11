pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories

// Brief 27 PR 2. The Voyage Retrospective card.
//
// A single card summarising the current voyage: four metrics (distance,
// countries, days, ports/sea) and the west-to-east span. All text is a
// bind to the Memories singleton - zero QML text literals. The card does
// not own its visibility; the screen decides when to show it.

Rectangle {
    id: root
    width: parent ? parent.width : 360
    implicitHeight: contentCol.implicitHeight + 32
    radius: 8
    color: Skin.card
    border.color: Skin.rule
    border.width: 1

    Column {
        id: contentCol
        anchors {
            left: parent.left
            right: parent.right
            top: parent.top
            margins: 16
        }
        spacing: 12

        Text {
            objectName: "voyageStatsTitle"
            text: Memories.voyageHeaderTitle
            color: Skin.ink
            font.family: Skin.fontSerif
            font.pixelSize: Theme.sp(18)
            font.bold: true
        }

        Column {
            width: parent.width
            spacing: 8

            // Sailed (distance)
            Row {
                spacing: 8
                Text {
                    objectName: "voyageStatsSailedLabel"
                    text: Memories.metricSailedLabel
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                }
                Text {
                    objectName: "voyageStatsDistanceValue"
                    text: Memories.voyageDistanceLine
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    font.bold: true
                    anchors.verticalCenter: parent.verticalCenter
                }
            }

            // Countries
            Row {
                spacing: 8
                Text {
                    objectName: "voyageStatsCountriesLabel"
                    text: Memories.metricCountriesLabel
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                }
                Text {
                    objectName: "voyageStatsCountriesValue"
                    text: Memories.voyageCountriesLine
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    font.bold: true
                    anchors.verticalCenter: parent.verticalCenter
                }
            }

            // Days
            Row {
                spacing: 8
                Text {
                    objectName: "voyageStatsDaysLabel"
                    text: Memories.metricDaysLabel
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                }
                Text {
                    objectName: "voyageStatsDurationValue"
                    text: Memories.voyageDurationLine
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    font.bold: true
                    anchors.verticalCenter: parent.verticalCenter
                }
            }

            // Ports & Sea
            Row {
                spacing: 8
                Text {
                    objectName: "voyageStatsPortsLabel"
                    text: Memories.metricPortsLabel
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                }
                Text {
                    objectName: "voyageStatsPortSeaValue"
                    text: Memories.voyagePortSeaLine
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    font.bold: true
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }

        Text {
            objectName: "voyageStatsSpan"
            width: parent.width
            text: Memories.voyageSpanLine
            visible: text.length > 0
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
        }
    }
}
