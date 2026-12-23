pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Travel

Column {
    id: section
    spacing: 8
    property string dateIso

    readonly property var items: {
        var _rev = Travel.revision;
        var _filter = Travel.activeFilter;
        var _date = dateIso;
        return Travel.itemsForDate(_date);
    }

    Row {
        width: parent.width
        spacing: 8

        Rectangle {
            height: 28
            width: filterRow.width + 8
            radius: 6
            color: Skin.kraft
            border.color: Skin.rule
            border.width: 1

            Row {
                id: filterRow
                anchors.centerIn: parent
                spacing: 4

                Rectangle {
                    height: 22
                    width: mineLabel.implicitWidth + 14
                    radius: 4
                    color: Travel.activeFilter === "mine" ? Skin.tabChoiceOn : Skin.tabChoiceOff

                    Text {
                        id: mineLabel
                        anchors.centerIn: parent
                        text: "Mine"
                        color: Travel.activeFilter === "mine" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.weight: Travel.activeFilter === "mine" ? Font.Bold : Font.Normal
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Travel.activeFilter = "mine"
                    }
                }

                Rectangle {
                    height: 22
                    width: allLabel.implicitWidth + 14
                    radius: 4
                    color: Travel.activeFilter === "all" ? Skin.tabChoiceOn : Skin.tabChoiceOff

                    Text {
                        id: allLabel
                        anchors.centerIn: parent
                        text: "All Travelers"
                        color: Travel.activeFilter === "all" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.weight: Travel.activeFilter === "all" ? Font.Bold : Font.Normal
                    }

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
                    onClicked: section.openTravelNew(section.dateIso, "flight")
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
                    onClicked: section.openTravelNew(section.dateIso, "hotel")
                }
            }
        }
    }

    Repeater {
        model: section.items

        delegate: TravelItemCard {
            required property var modelData
            width: section.width
            itemData: modelData
            onEditRequested: function(id) { section.openTravelEdit(id) }
            onCloneRequested: function(id) { section.openTravelClone(id) }
            onShareRequested: function(id) { Travel.shareItem(id) }
        }
    }

    property string travelMode: ""
    property string travelDate: ""
    property string travelType: ""
    property string travelId: ""

    function openTravelNew(date, type) {
        section.travelMode = "new"
        section.travelDate = date
        section.travelType = type
        if (travelLoader.item) {
            travelLoader.item.openForNew(date, type)
            return
        }
        travelLoader.active = true
    }
    function openTravelEdit(id) {
        section.travelMode = "edit"
        section.travelId = id
        if (travelLoader.item) {
            travelLoader.item.openForEdit(id)
            return
        }
        travelLoader.active = true
    }
    function openTravelClone(id) {
        section.travelMode = "clone"
        section.travelId = id
        if (travelLoader.item) {
            travelLoader.item.openForClone(id)
            return
        }
        travelLoader.active = true
    }

    Loader {
        id: travelLoader
        active: false
        source: "qrc:/qt/qml/TripPlanner/Overlays/qml/travel/TravelItemSheet.qml"
        onLoaded: {
            if (section.travelMode === "new")
                item.openForNew(section.travelDate, section.travelType)
            else if (section.travelMode === "edit")
                item.openForEdit(section.travelId)
            else if (section.travelMode === "clone")
                item.openForClone(section.travelId)
        }
    }
}
