pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Travel
import TripPlanner.RouteMap

Popup {
    id: sheet
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    anchors.centerIn: Overlay.overlay
    width: Math.min(Overlay.overlay ? Overlay.overlay.width - 24 : 380, 380)
    height: Math.min(Overlay.overlay ? Overlay.overlay.height - 40 : 640, 640)
    padding: 16

    property string editingId: ""
    property string itemDate: ""
    property string itemType: "flight" // "flight" or "hotel"
    property string selectedTraveler: "all"
    property bool isCloning: false
    property var flightLegs: []
    property bool showManualFlightDetails: false

    Connections {
        target: Travel
        function onFlightLookupCompleted(success, result, error) {
            if (success && result) {
                if (result.airline && (!airlineInput.text || airlineInput.text.length === 0)) {
                    airlineInput.text = result.airline;
                }
                if (result.flightNumber && (!flightNoInput.text || flightNoInput.text.length === 0)) {
                    flightNoInput.text = result.flightNumber;
                }
                if (result.legs && result.legs.length > 0) {
                    sheet.flightLegs = result.legs;
                    var first = result.legs[0];
                    var last = result.legs[result.legs.length - 1];
                    depAirportInput.text = first.departureAirport ? first.departureAirport : "";
                    depTimeInput.text = first.departureTime ? first.departureTime : "";
                    arrAirportInput.text = last.arrivalAirport ? last.arrivalAirport : "";
                    arrTimeInput.text = last.arrivalTime ? last.arrivalTime : "";
                }
            }
        }
    }

    function openForNew(date, type) {
        sheet.isCloning = false
        sheet.editingId = ""
        sheet.itemDate = date
        sheet.itemType = type ? type : "flight"
        sheet.selectedTraveler = Travel.activeTravelerId ? Travel.activeTravelerId : "all"
        sheet.flightLegs = []
        sheet.showManualFlightDetails = false

        airlineInput.text = ""
        flightNoInput.text = ""
        depAirportInput.text = ""
        depTimeInput.text = ""
        arrAirportInput.text = ""
        arrTimeInput.text = ""
        seatInput.text = ""
        confInput.text = ""
        notesInput.text = ""

        hotelNameInput.text = ""
        hotelAddressInput.text = ""
        checkOutDateInput.text = ""
        hotelConfInput.text = ""

        sheet.open()
    }

    function openForEdit(id) {
        var item = Travel.itemById(id)
        if (!item || !item.id) return

        sheet.isCloning = false
        sheet.editingId = item.id
        sheet.itemDate = item.date
        sheet.itemType = item.itemType
        sheet.selectedTraveler = item.travelerId
        sheet.flightLegs = item.legs ? item.legs : []
        sheet.showManualFlightDetails = (sheet.flightLegs.length === 0)

        airlineInput.text = item.airline ? item.airline : ""
        flightNoInput.text = item.flightNumber ? item.flightNumber : ""
        depAirportInput.text = item.departureAirport ? item.departureAirport : ""
        depTimeInput.text = item.departureTime ? item.departureTime : ""
        arrAirportInput.text = item.arrivalAirport ? item.arrivalAirport : ""
        arrTimeInput.text = item.arrivalTime ? item.arrivalTime : ""
        seatInput.text = item.seat ? item.seat : ""
        confInput.text = item.confirmation ? item.confirmation : ""
        notesInput.text = item.notes ? item.notes : ""

        hotelNameInput.text = item.hotelName ? item.hotelName : ""
        hotelAddressInput.text = item.address ? item.address : ""
        checkOutDateInput.text = item.endDate ? item.endDate : ""
        hotelConfInput.text = item.confirmation ? item.confirmation : ""

        sheet.open()
    }

    function openForClone(id) {
        openForEdit(id)
        sheet.isCloning = true
        sheet.editingId = "" // Clears ID so it saves as a new cloned item
        
        var current = sheet.selectedTraveler
        if (current === "kelby") sheet.selectedTraveler = "jill"
        else if (current === "jill") sheet.selectedTraveler = "kelby"
        else if (current === "clint") sheet.selectedTraveler = "dawnell"
        else if (current === "dawnell") sheet.selectedTraveler = "clint"
        else sheet.selectedTraveler = "jill"

        seatInput.text = "" // Prompts for new seat
    }

    background: Rectangle {
        color: Skin.card
        radius: 12
        border.color: Skin.rule
        border.width: 1
    }

    Overlay.modal: Rectangle {
        color: Skin.scrim
    }

    contentItem: Flickable {
        contentWidth: width
        contentHeight: formCol.implicitHeight + 20
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: formCol
            width: parent.width
            spacing: 12

            Text {
                text: sheet.editingId.length > 0 
                    ? ("Edit " + (sheet.itemType === "flight" ? "Flight" : "Hotel"))
                    : (sheet.isCloning 
                        ? ("Clone " + (sheet.itemType === "flight" ? "Flight" : "Hotel"))
                        : ("Add " + (sheet.itemType === "flight" ? "Flight" : "Hotel")))
                color: Skin.navy
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(20)
                font.weight: Font.Bold
            }

            // Type selector (Flight vs Hotel)
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Rectangle {
                    Layout.fillWidth: true
                    height: 32
                    radius: 4
                    color: sheet.itemType === "flight" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    Text {
                        anchors.centerIn: parent
                        text: "Flight"
                        color: sheet.itemType === "flight" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.weight: Font.DemiBold
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: sheet.itemType = "flight"
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 32
                    radius: 4
                    color: sheet.itemType === "hotel" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    Text {
                        anchors.centerIn: parent
                        text: "Hotel"
                        color: sheet.itemType === "hotel" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.weight: Font.DemiBold
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: sheet.itemType = "hotel"
                    }
                }
            }

            // Traveler selector pills
            Text {
                text: "Traveler"
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                Repeater {
                    model: [
                        { id: "all", label: "Everyone" },
                        { id: "kelby", label: "Kelby" },
                        { id: "jill", label: "Jill" },
                        { id: "clint", label: "Clint" },
                        { id: "dawnell", label: "Dawnell" }
                    ]
                    delegate: Rectangle {
                        required property var modelData
                        Layout.fillWidth: true
                        height: 28
                        radius: 4
                        color: sheet.selectedTraveler === modelData.id ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.centerIn: parent
                            text: modelData.label
                            color: sheet.selectedTraveler === modelData.id ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            font.weight: Font.DemiBold
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: sheet.selectedTraveler = modelData.id
                        }
                    }
                }
            }

            // Flight fields
            ColumnLayout {
                visible: sheet.itemType === "flight"
                Layout.fillWidth: true
                spacing: 8

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    TextField {
                        id: airlineInput
                        Layout.fillWidth: true
                        placeholderText: "Airline (e.g. Delta)"
                        font.pixelSize: Theme.sp(13)
                    }
                    TextField {
                        id: flightNoInput
                        Layout.preferredWidth: 100
                        placeholderText: "Flight #"
                        font.pixelSize: Theme.sp(13)
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    TextField {
                        id: confInput
                        Layout.fillWidth: true
                        placeholderText: "Confirmation #"
                        font.pixelSize: Theme.sp(13)
                    }
                    TextField {
                        id: seatInput
                        Layout.preferredWidth: 110
                        placeholderText: "Seat (e.g. 23A)"
                        font.pixelSize: Theme.sp(13)
                    }
                }

                // AI Look Up Button
                Rectangle {
                    Layout.fillWidth: true
                    height: 36
                    radius: 6
                    color: Travel.isLookingUpFlight ? Skin.actionButtonOff : Skin.actionButtonOn

                    RowLayout {
                        anchors.centerIn: parent
                        spacing: 6
                        Text {
                            text: "✨"
                            font.pixelSize: Theme.sp(13)
                        }
                        Text {
                            text: Travel.isLookingUpFlight ? "Looking up on Fleet AI..." : "Look Up Flight (Fleet AI)"
                            color: Travel.isLookingUpFlight ? Skin.actionButtonOffText : Skin.actionButtonOnText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            font.weight: Font.DemiBold
                        }
                    }

                    MouseArea {
                        anchors.fill: parent
                        enabled: !Travel.isLookingUpFlight
                        onClicked: Travel.lookupFlight(airlineInput.text, flightNoInput.text, sheet.itemDate)
                    }
                }

                // Cute cartoon route map preview
                FlightRouteMap {
                    visible: sheet.flightLegs && sheet.flightLegs.length > 0
                    legs: sheet.flightLegs
                    Layout.fillWidth: true
                }

                // Connecting Legs List
                ColumnLayout {
                    visible: sheet.flightLegs && sheet.flightLegs.length > 0
                    Layout.fillWidth: true
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: "Flight Legs (" + sheet.flightLegs.length + ")"
                            color: Skin.navy
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            font.weight: Font.DemiBold
                        }
                        Item { Layout.fillWidth: true }
                        Rectangle {
                            height: 22
                            width: addLegText.implicitWidth + 12
                            radius: 3
                            color: Skin.kraft
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                id: addLegText
                                anchors.centerIn: parent
                                text: "+ Add Connection"
                                color: Skin.navy
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(10)
                                font.weight: Font.Medium
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: {
                                    var current = sheet.flightLegs.slice();
                                    var nextIdx = current.length + 1;
                                    var lastArr = current.length > 0 ? current[current.length - 1].arrivalAirport : "";
                                    var lastArrCity = current.length > 0 ? current[current.length - 1].arrivalCity : "";
                                    current.push({
                                        legIndex: nextIdx,
                                        airline: airlineInput.text,
                                        flightNumber: flightNoInput.text,
                                        departureAirport: lastArr,
                                        departureCity: lastArrCity,
                                        departureTime: "",
                                        arrivalAirport: "",
                                        arrivalCity: "",
                                        arrivalTime: "",
                                        seat: seatInput.text
                                    });
                                    sheet.flightLegs = current;
                                }
                            }
                        }
                    }

                    Repeater {
                        model: sheet.flightLegs
                        delegate: Rectangle {
                            id: legCard
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            implicitHeight: legCol.implicitHeight + 12
                            radius: 6
                            color: Skin.card
                            border.color: Skin.rule
                            border.width: 1

                            ColumnLayout {
                                id: legCol
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 4

                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: "Leg " + (legCard.index + 1) + ": " + (legCard.modelData.departureAirport || "DEP") + " ➔ " + (legCard.modelData.arrivalAirport || "ARR")
                                        color: Skin.ink
                                        font.family: Skin.fontSans
                                        font.pixelSize: Theme.sp(11)
                                        font.weight: Font.DemiBold
                                    }
                                    Item { Layout.fillWidth: true }
                                    Text {
                                        visible: sheet.flightLegs.length > 1
                                        text: "✕"
                                        color: Skin.penRed
                                        font.pixelSize: Theme.sp(11)
                                        MouseArea {
                                            anchors.fill: parent
                                            onClicked: {
                                                var arr = sheet.flightLegs.slice();
                                                arr.splice(legCard.index, 1);
                                                sheet.flightLegs = arr;
                                            }
                                        }
                                    }
                                }

                                Text {
                                    text: (legCard.modelData.departureCity ? legCard.modelData.departureCity + " (" + legCard.modelData.departureAirport + ")" : legCard.modelData.departureAirport)
                                          + (legCard.modelData.departureTime ? " at " + legCard.modelData.departureTime : "")
                                          + "  ➔  "
                                          + (legCard.modelData.arrivalCity ? legCard.modelData.arrivalCity + " (" + legCard.modelData.arrivalAirport + ")" : legCard.modelData.arrivalAirport)
                                          + (legCard.modelData.arrivalTime ? " at " + legCard.modelData.arrivalTime : "")
                                    color: Skin.muted
                                    font.family: Skin.fontSans
                                    font.pixelSize: Theme.sp(10)
                                    Layout.fillWidth: true
                                    wrapMode: Text.WordWrap
                                }
                            }
                        }
                    }
                }

                // Collapsible manual entry toggle
                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    Text {
                        text: sheet.showManualFlightDetails ? "▼ Hide Manual Details" : "▶ Show Manual Airport/Time Details"
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: sheet.showManualFlightDetails = !sheet.showManualFlightDetails
                    }
                }

                ColumnLayout {
                    visible: sheet.showManualFlightDetails
                    Layout.fillWidth: true
                    spacing: 8

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        TextField {
                            id: depAirportInput
                            Layout.preferredWidth: 90
                            placeholderText: "Dep Airport"
                            font.pixelSize: Theme.sp(13)
                        }
                        TextField {
                            id: depTimeInput
                            Layout.fillWidth: true
                            placeholderText: "Dep Time (e.g. 7:15 AM)"
                            font.pixelSize: Theme.sp(13)
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8
                        TextField {
                            id: arrAirportInput
                            Layout.preferredWidth: 90
                            placeholderText: "Arr Airport"
                            font.pixelSize: Theme.sp(13)
                        }
                        TextField {
                            id: arrTimeInput
                            Layout.fillWidth: true
                            placeholderText: "Arr Time (e.g. 3:45 PM)"
                            font.pixelSize: Theme.sp(13)
                        }
                    }
                }
            }

            // Hotel fields
            ColumnLayout {
                visible: sheet.itemType === "hotel"
                Layout.fillWidth: true
                spacing: 8

                TextField {
                    id: hotelNameInput
                    Layout.fillWidth: true
                    placeholderText: "Hotel Name (e.g. Marriott Marquis)"
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: hotelAddressInput
                    Layout.fillWidth: true
                    placeholderText: "Address / Neighborhood"
                    font.pixelSize: Theme.sp(13)
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    TextField {
                        id: checkOutDateInput
                        Layout.fillWidth: true
                        placeholderText: "Check-out Date (YYYY-MM-DD)"
                        font.pixelSize: Theme.sp(13)
                    }
                    TextField {
                        id: hotelConfInput
                        Layout.fillWidth: true
                        placeholderText: "Confirmation #"
                        font.pixelSize: Theme.sp(13)
                    }
                }
            }

            TextField {
                id: notesInput
                Layout.fillWidth: true
                placeholderText: "Notes / Details"
                font.pixelSize: Theme.sp(13)
            }

            // Action Buttons
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Layout.topMargin: 8

                Rectangle {
                    visible: sheet.editingId.length > 0
                    Layout.preferredWidth: 70
                    height: 38
                    radius: 4
                    color: Skin.kraft
                    border.color: Skin.penRed
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: "Delete"
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            Travel.deleteItem(sheet.editingId)
                            sheet.close()
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 38
                    radius: 4
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: "Cancel"
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: sheet.close()
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    height: 38
                    radius: 4
                    color: Skin.navy

                    Text {
                        anchors.centerIn: parent
                        text: "Save"
                        color: Skin.frame
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(14)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            if (sheet.itemType === "flight") {
                                var finalLegs = sheet.flightLegs;
                                if (!finalLegs || finalLegs.length === 0) {
                                    finalLegs = [{
                                        legIndex: 1,
                                        airline: airlineInput.text,
                                        flightNumber: flightNoInput.text,
                                        departureAirport: depAirportInput.text,
                                        departureCity: depAirportInput.text,
                                        departureTime: depTimeInput.text,
                                        arrivalAirport: arrAirportInput.text,
                                        arrivalCity: arrAirportInput.text,
                                        arrivalTime: arrTimeInput.text,
                                        seat: seatInput.text
                                    }];
                                }
                                Travel.saveFlightWithLegs(
                                    sheet.editingId,
                                    sheet.itemDate,
                                    sheet.selectedTraveler,
                                    airlineInput.text,
                                    flightNoInput.text,
                                    confInput.text,
                                    seatInput.text,
                                    notesInput.text,
                                    finalLegs
                                )
                            } else {
                                Travel.saveHotel(
                                    sheet.editingId,
                                    sheet.itemDate,
                                    checkOutDateInput.text,
                                    sheet.selectedTraveler,
                                    hotelNameInput.text,
                                    hotelAddressInput.text,
                                    hotelConfInput.text,
                                    "",
                                    notesInput.text
                                )
                            }
                            sheet.close()
                        }
                    }
                }
            }
        }
    }
}
