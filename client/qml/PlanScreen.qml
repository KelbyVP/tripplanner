pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Overlays
import TripPlanner.Ports
import TripPlanner.Plan

// TP-14 Plan home: trip hero + add-to-trip tiles + interactive segments + Ports list (Brief 16).
Item {
    id: screen
    objectName: "planScreen"

    function syncTripChrome() {
        Plan.setActiveTrip(TripGate.activeTripId, TripGate.activeTripName,
                           TripGate.activeTripKind, TripGate.activeTripStart,
                           TripGate.activeTripEnd)
    }

    function openNewSegment(defaultKind) {
        segmentPopup.editingId = ""
        segmentPopup.chosenKind = defaultKind || "sail"
        segOperatorField.text = ""
        segVehicleField.text = ""
        segStartField.text = TripGate.activeTripStart
        segEndField.text = TripGate.activeTripEnd
        segmentPopup.offsetMin = 0
        segmentPopup.open()
    }

    function openEditSegment(id, kind, operatorName, vehicleName, startIso, endIso, clockOffsetMin) {
        segmentPopup.editingId = id
        segmentPopup.chosenKind = kind || "sail"
        segOperatorField.text = operatorName || ""
        segVehicleField.text = vehicleName || ""
        segStartField.text = startIso || ""
        segEndField.text = endIso || ""
        segmentPopup.offsetMin = clockOffsetMin || 0
        segmentPopup.open()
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
                    onClicked: screen.openNewSegment("sail")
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
                    onClicked: Plan.requestFlightSheet()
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
                    onClicked: Plan.requestHotelSheet()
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
                    onClicked: screen.openNewSegment("drive")
                }
            }
        }

        // Interactive Plan.segments section (add / edit / delete).
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.pageInset
            Layout.rightMargin: Theme.pageInset
            Layout.topMargin: Theme.sp(14)

            Text {
                text: Plan.segmentsSectionLabel
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(18)
                Layout.fillWidth: true
            }

            Rectangle {
                objectName: "planAddSegment"
                width: addSegText.implicitWidth + 20
                height: Math.max(32, Math.ceil(Theme.sp(28)))
                radius: 4
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Text {
                    id: addSegText
                    anchors.centerIn: parent
                    text: Plan.addSegmentLabel
                    color: Skin.navy
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    font.weight: Font.DemiBold
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: screen.openNewSegment("drive")
                }
            }
        }

        ListView {
            id: segmentsList
            objectName: "planSegmentsList"
            visible: Plan.segmentCount > 0
            Layout.fillWidth: true
            Layout.leftMargin: Theme.pageInset
            Layout.rightMargin: Theme.pageInset
            Layout.topMargin: Theme.sp(8)
            Layout.preferredHeight: Math.min(Theme.sp(180), contentHeight)
            clip: true
            spacing: Theme.sp(6)
            model: Plan.segments
            boundsBehavior: Flickable.StopAtBounds

            delegate: Rectangle {
                id: segRow
                required property string segmentId
                required property string kind
                required property string kindLabel
                required property string operatorName
                required property string vehicleName
                required property string startIso
                required property string endIso
                required property int clockOffsetMin
                required property string summaryLine

                width: segmentsList.width
                height: Math.max(Theme.sp(48), segInfoCol.implicitHeight + 14)
                radius: 4
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Column {
                    id: segInfoCol
                    anchors.left: parent.left
                    anchors.right: segButtons.left
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.margins: 10
                    spacing: 2

                    Text {
                        width: parent.width
                        text: segRow.kindLabel
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }

                    Text {
                        width: parent.width
                        visible: segRow.summaryLine.length > 0
                        text: segRow.summaryLine
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        elide: Text.ElideRight
                    }
                }

                Row {
                    id: segButtons
                    anchors.right: parent.right
                    anchors.rightMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 8

                    Text {
                        objectName: "planEditSegment"
                        text: Plan.editActionLabel
                        color: Skin.navy
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.DemiBold
                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -4
                            onClicked: screen.openEditSegment(segRow.segmentId,
                                                              segRow.kind,
                                                              segRow.operatorName,
                                                              segRow.vehicleName,
                                                              segRow.startIso,
                                                              segRow.endIso,
                                                              segRow.clockOffsetMin)
                        }
                    }

                    Text {
                        objectName: "planDeleteSegment"
                        text: Plan.deleteActionLabel
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.DemiBold
                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -4
                            onClicked: Plan.removeSegment(segRow.segmentId)
                        }
                    }
                }
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.leftMargin: Theme.pageInset
            Layout.rightMargin: Theme.pageInset
            Layout.topMargin: Theme.sp(14)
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

    Popup {
        id: segmentPopup
        objectName: "planSegmentPopup"
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        anchors.centerIn: Overlay.overlay
        width: Math.min(Overlay.overlay ? Overlay.overlay.width - 24 : 360, 360)
        padding: 16

        property string editingId: ""
        property string chosenKind: "sail"
        property int offsetMin: 0

        background: Rectangle {
            color: Skin.card
            radius: 10
            border.color: Skin.rule
            border.width: 1
        }

        Overlay.modal: Rectangle {
            color: Skin.scrim
        }

        contentItem: ColumnLayout {
            spacing: 10

            Text {
                text: segmentPopup.editingId.length > 0
                    ? Plan.editSegmentTitle : Plan.newSegmentTitle
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(20)
                font.weight: Font.Bold
            }

            Flow {
                Layout.fillWidth: true
                spacing: 6

                Repeater {
                    model: Plan.segmentKindOptions
                    delegate: Rectangle {
                        required property var modelData
                        width: segKindLabel.implicitWidth + 20
                        height: Math.max(30, Math.ceil(Theme.sp(26)))
                        radius: 4
                        color: segmentPopup.chosenKind === modelData.kind
                            ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: segKindLabel
                            anchors.centerIn: parent
                            text: modelData.label
                            color: segmentPopup.chosenKind === modelData.kind
                                ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            font.weight: Font.DemiBold
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: segmentPopup.chosenKind = modelData.kind
                        }
                    }
                }
            }

            TextField {
                id: segOperatorField
                objectName: "planSegmentOperator"
                Layout.fillWidth: true
                placeholderText: Plan.operatorPlaceholder
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
            }

            TextField {
                id: segVehicleField
                objectName: "planSegmentVehicle"
                Layout.fillWidth: true
                placeholderText: Plan.vehiclePlaceholder
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(14)
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                TextField {
                    id: segStartField
                    objectName: "planSegmentStart"
                    Layout.fillWidth: true
                    placeholderText: Plan.startPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: segEndField
                    objectName: "planSegmentEnd"
                    Layout.fillWidth: true
                    placeholderText: Plan.endPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Text {
                    text: Plan.clockOffsetTitle
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                    Layout.fillWidth: true
                }

                Rectangle {
                    width: minusOffText.implicitWidth + 16
                    height: Math.max(30, Math.ceil(Theme.sp(26)))
                    radius: 4
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        id: minusOffText
                        anchors.centerIn: parent
                        text: Plan.minusOffsetLabel
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: segmentPopup.offsetMin = Math.max(-720, segmentPopup.offsetMin - 30)
                    }
                }

                Text {
                    text: Plan.formatClockOffset(segmentPopup.offsetMin)
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                    font.weight: Font.DemiBold
                }

                Rectangle {
                    width: plusOffText.implicitWidth + 16
                    height: Math.max(30, Math.ceil(Theme.sp(26)))
                    radius: 4
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        id: plusOffText
                        anchors.centerIn: parent
                        text: Plan.plusOffsetLabel
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: segmentPopup.offsetMin = Math.min(840, segmentPopup.offsetMin + 30)
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Layout.topMargin: 4

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.sp(40)
                    radius: 4
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        anchors.centerIn: parent
                        text: Plan.cancelActionLabel
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: segmentPopup.close()
                    }
                }

                Rectangle {
                    objectName: "planSegmentSave"
                    Layout.fillWidth: true
                    Layout.preferredHeight: Theme.sp(40)
                    radius: 4
                    color: Skin.navy
                    Text {
                        anchors.centerIn: parent
                        text: Plan.saveActionLabel
                        color: Skin.frame
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        font.weight: Font.DemiBold
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            Plan.saveSegmentDetails(segmentPopup.editingId,
                                                    segmentPopup.chosenKind,
                                                    segOperatorField.text,
                                                    segVehicleField.text,
                                                    segStartField.text,
                                                    segEndField.text,
                                                    segmentPopup.offsetMin)
                            segmentPopup.close()
                        }
                    }
                }
            }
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
