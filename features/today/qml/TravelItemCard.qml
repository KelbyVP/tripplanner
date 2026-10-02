pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin

Rectangle {
    id: card
    required property var itemData
    signal editRequested(string itemId)
    signal cloneRequested(string itemId)
    signal shareRequested(string itemId)

    Layout.fillWidth: true
    implicitHeight: col.implicitHeight + 24
    color: Skin.card
    radius: 8
    border.color: Skin.rule
    border.width: itemData.isMine ? 1.5 : 1

    ColumnLayout {
        id: col
        anchors.fill: parent
        anchors.margins: 12
        spacing: 6

        RowLayout {
            Layout.fillWidth: true

            Rectangle {
                height: 22
                width: travelerText.implicitWidth + 14
                radius: 4
                color: itemData.isMine ? Skin.tabChoiceOn : Skin.tabChoiceOff
                border.color: Skin.rule
                border.width: 1

                Text {
                    id: travelerText
                    anchors.centerIn: parent
                    text: itemData.travelerName
                    color: card.itemData.isMine ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    font.weight: Font.DemiBold
                }
            }

            Rectangle {
                height: 22
                width: typeText.implicitWidth + 12
                radius: 4
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                Text {
                    id: typeText
                    anchors.centerIn: parent
                    text: card.itemData.itemType === "flight" ? "Flight" : "Hotel"
                    color: Skin.navy
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    font.weight: Font.DemiBold
                }
            }

            Item { Layout.fillWidth: true }

            // Share button
            Rectangle {
                width: 28
                height: 28
                radius: 14
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: "↗"
                    color: Skin.ink
                    font.pixelSize: Theme.sp(14)
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: card.shareRequested(card.itemData.id)
                }
            }

            // Edit button
            Rectangle {
                width: 28
                height: 28
                radius: 14
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: "✎"
                    color: Skin.ink
                    font.pixelSize: Theme.sp(13)
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: card.editRequested(card.itemData.id)
                }
            }
        }

        // Title
        Text {
            text: card.itemData.title
            color: Skin.ink
            font.family: Skin.fontSerif
            font.pixelSize: Theme.sp(16)
            font.weight: Font.Bold
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }

        // Route / schedule details
        Text {
            text: card.itemData.details
            color: Skin.navy
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(13)
            font.weight: Font.Medium
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }

        // The map document loads only for a flight that has legs.
        Loader {
            id: routeMap
            visible: card.itemData.itemType === "flight" && card.itemData.legs && card.itemData.legs.length > 0
            active: routeMap.visible
            source: "qrc:/qt/qml/TripPlanner/RouteMap/qml/travel/FlightRouteMap.qml"
            Layout.fillWidth: true
            Layout.preferredHeight: routeMap.item ? routeMap.item.implicitHeight : 0
            Layout.topMargin: 2
            Layout.bottomMargin: 2
        }
        Binding {
            target: routeMap.item
            property: "legs"
            when: routeMap.item !== null
            value: card.itemData.legs ? card.itemData.legs : []
        }

        // Notes if present
        Text {
            visible: card.itemData.notes && card.itemData.notes.length > 0
            text: card.itemData.notes ? card.itemData.notes : ""
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
        }

        // Clone button (e.g. Jill cloning for Kelby with new seat)
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            visible: card.itemData.itemType === "flight"

            Item { Layout.fillWidth: true }

            Rectangle {
                height: 26
                width: cloneLabel.implicitWidth + 16
                radius: 4
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                Text {
                    id: cloneLabel
                    anchors.centerIn: parent
                    text: "+ Assign to Co-Traveler"
                    color: Skin.navy
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    font.weight: Font.DemiBold
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: card.cloneRequested(card.itemData.id)
                }
            }
        }
    }
}
