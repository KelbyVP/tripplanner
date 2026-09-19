pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Travel
import TripPlanner.Today

Column {
    id: section
    spacing: 8

    readonly property var items: {
        var _rev = Travel.revision;
        var _filter = Travel.activeFilter;
        var _date = Today.currentDateIso;
        return Travel.itemsForDate(_date);
    }

    Row {
        width: parent.width
        spacing: 8

        Rectangle {
            height: 28
            width: filterRow.width + 12
            radius: 4
            color: Skin.kraft
            border.color: Skin.rule
            border.width: 1

            Row {
                id: filterRow
                anchors.centerIn: parent
                spacing: 6

                Text {
                    text: "Mine"
                    color: Travel.activeFilter === "mine" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    font.weight: Travel.activeFilter === "mine" ? Font.Bold : Font.Normal

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Travel.activeFilter = "mine"
                    }
                }

                Text {
                    text: "|"
                    color: Skin.rule
                    font.pixelSize: Theme.sp(11)
                }

                Text {
                    text: "All Travelers"
                    color: Travel.activeFilter === "all" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    font.weight: Travel.activeFilter === "all" ? Font.Bold : Font.Normal

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Travel.activeFilter = "all"
                    }
                }
            }
        }

        Item {
            width: Math.max(0, section.width - filterRow.parent.width - addButtons.width - 16)
            height: 1
        }

        Row {
            id: addButtons
            spacing: 6

            Rectangle {
                height: 28
                width: addFlightText.implicitWidth + 14
                radius: 4
                color: Skin.navy

                Text {
                    id: addFlightText
                    anchors.centerIn: parent
                    text: "+ Flight"
                    color: Skin.frame
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    font.weight: Font.DemiBold
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: travelSheet.openForNew(Today.currentDateIso, "flight")
                }
            }

            Rectangle {
                height: 28
                width: addHotelText.implicitWidth + 14
                radius: 4
                color: Skin.navy

                Text {
                    id: addHotelText
                    anchors.centerIn: parent
                    text: "+ Hotel"
                    color: Skin.frame
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    font.weight: Font.DemiBold
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: travelSheet.openForNew(Today.currentDateIso, "hotel")
                }
            }
        }
    }

    Repeater {
        model: section.items

        delegate: TravelItemCard {
            width: section.width
            itemData: modelData
            onEditRequested: function(id) { travelSheet.openForEdit(id) }
            onCloneRequested: function(id) { travelSheet.openForClone(id) }
            onShareRequested: function(id) { Travel.shareItem(id) }
        }
    }

    TravelItemSheet {
        id: travelSheet
    }
}
