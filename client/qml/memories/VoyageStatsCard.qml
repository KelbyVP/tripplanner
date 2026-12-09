pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Memories

// Brief 27 K4..K10. Voyage statistics retrospective card in Memories.
// Every string arrives finished from Memories (VoyageStatsVM); zero QML literals.
Rectangle {
    id: card
    objectName: "voyageStatsCard"
    visible: Memories.voyageStatsAvailable && !Memories.trashOpen
    height: visible ? cardColumn.implicitHeight + 24 : 0
    radius: 6
    color: Skin.card
    border.color: Skin.rule
    border.width: 1

    Column {
        id: cardColumn
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        spacing: 8

        Item {
            width: parent.width
            height: Math.max(headerTitle.implicitHeight, spanText.implicitHeight)

            Text {
                id: headerTitle
                objectName: "voyageStatsTitle"
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: Memories.voyageHeaderTitle
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(15)
                font.weight: Font.Bold
            }

            Text {
                id: spanText
                objectName: "voyageStatsSpan"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                visible: Memories.voyageSpanLine.length > 0
                text: Memories.voyageSpanLine
                color: Skin.navy
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
            }
        }

        Row {
            width: parent.width
            spacing: 8

            Column {
                width: (parent.width - 24) / 4
                spacing: 2
                Text {
                    objectName: "voyageStatsDistance"
                    width: parent.width
                    text: Memories.voyageDistanceLine
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    width: parent.width
                    text: Memories.metricSailedLabel
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    elide: Text.ElideRight
                }
            }

            Column {
                width: (parent.width - 24) / 4
                spacing: 2
                Text {
                    objectName: "voyageStatsCountries"
                    width: parent.width
                    text: Memories.voyageCountriesLine
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    width: parent.width
                    text: Memories.metricCountriesLabel
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    elide: Text.ElideRight
                }
            }

            Column {
                width: (parent.width - 24) / 4
                spacing: 2
                Text {
                    objectName: "voyageStatsDuration"
                    width: parent.width
                    text: Memories.voyageDurationLine
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    width: parent.width
                    text: Memories.metricDaysLabel
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    elide: Text.ElideRight
                }
            }

            Column {
                width: (parent.width - 24) / 4
                spacing: 2
                Text {
                    objectName: "voyageStatsPortSea"
                    width: parent.width
                    text: Memories.voyagePortSeaLine
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    width: parent.width
                    text: Memories.metricPortsLabel
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    elide: Text.ElideRight
                }
            }
        }
    }
}
