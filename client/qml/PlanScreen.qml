pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Overlays
import TripPlanner.Ports
import TripPlanner.Plan

// TP-14 Plan home: trip hero + add-to-trip tiles + Ports list (Brief 16).
Item {
    id: screen
    objectName: "planScreen"

    function syncTripChrome() {
        Plan.setActiveTrip(TripGate.activeTripId, TripGate.activeTripName,
                           TripGate.activeTripKind, TripGate.activeTripStart,
                           TripGate.activeTripEnd)
    }

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    JournalGrain {
        anchors.fill: parent
    }

    ColumnLayout {
        width: Math.min(parent.width, Theme.contentMaxWidth)
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 0

        Column {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.pageInset
            Layout.rightMargin: Theme.pageInset
            Layout.topMargin: Theme.sp(12)
            spacing: Theme.sp(4)

            Text {
                objectName: "planTripName"
                width: parent.width
                text: Plan.tripName
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(28)
                font.weight: Font.Bold
                wrapMode: Text.WordWrap
            }

            Text {
                objectName: "planTripMeta"
                width: parent.width
                visible: Plan.tripKindLabel.length > 0 || Plan.tripDateSpan.length > 0
                text: Plan.tripKindLabel
                      + (Plan.tripKindLabel.length && Plan.tripDateSpan.length ? " · " : "")
                      + Plan.tripDateSpan
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
            }
        }

        GridLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.pageInset
            Layout.rightMargin: Theme.pageInset
            Layout.topMargin: Theme.sp(12)
            columns: Viewport.compact ? 2 : 4
            columnSpacing: Theme.sp(10)
            rowSpacing: Theme.sp(10)

            Rectangle {
                objectName: "planTileCruise"
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.sp(64)
                radius: 4
                color: Skin.card
                border.color: Skin.rule
                border.width: 1
                Text {
                    anchors.centerIn: parent
                    text: Plan.cruiseTileLabel
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(16)
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: Plan.addCruise()
                }
            }

            Rectangle {
                objectName: "planTileFlight"
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.sp(64)
                radius: 4
                color: Skin.card
                border.color: Skin.rule
                border.width: 1
                Text {
                    anchors.centerIn: parent
                    text: Plan.flightTileLabel
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(16)
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: Plan.addFlightSegment()
                }
            }

            Rectangle {
                objectName: "planTileHotel"
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.sp(64)
                radius: 4
                color: Skin.card
                border.color: Skin.rule
                border.width: 1
                Text {
                    anchors.centerIn: parent
                    text: Plan.hotelTileLabel
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(16)
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: Plan.addStaySegment()
                }
            }

            Rectangle {
                objectName: "planTileOther"
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.sp(64)
                radius: 4
                color: Skin.card
                border.color: Skin.rule
                border.width: 1
                Text {
                    anchors.centerIn: parent
                    text: Plan.otherTileLabel
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(16)
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: Plan.addDriveSegment()
                }
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.pageInset
            Layout.rightMargin: Theme.pageInset
            Layout.topMargin: Theme.sp(16)
            text: Plan.portsSectionLabel
            color: Skin.ink
            font.family: Skin.fontSerif
            font.pixelSize: Theme.sp(18)
        }

        PortsScreen {
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }

    TravelItemSheet {
        id: bookingSheet
    }

    Connections {
        target: Plan
        function onOpenFlightSheet() {
            bookingSheet.openForNew("", "flight")
        }
        function onOpenHotelSheet() {
            bookingSheet.openForNew("", "hotel")
        }
    }

    Component.onCompleted: {
        screen.syncTripChrome()
        Ports.refresh()
    }

    Connections {
        target: TripGate
        function onActiveTripChanged() { screen.syncTripChrome() }
    }
}
