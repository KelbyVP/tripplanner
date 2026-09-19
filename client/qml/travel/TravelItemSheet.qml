pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Travel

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

    function openForNew(date, type) {
        sheet.isCloning = false
        sheet.editingId = ""
        sheet.itemDate = date
        sheet.itemType = type ? type : "flight"
        sheet.selectedTraveler = Travel.activeTravelerId ? Travel.activeTravelerId : "all"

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

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 8
                    TextField {
                        id: seatInput
                        Layout.preferredWidth: 110
                        placeholderText: "Seat (e.g. 23A)"
                        font.pixelSize: Theme.sp(13)
                    }
                    TextField {
                        id: confInput
                        Layout.fillWidth: true
                        placeholderText: "Confirmation #"
                        font.pixelSize: Theme.sp(13)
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
                                Travel.saveFlight(
                                    sheet.editingId,
                                    sheet.itemDate,
                                    sheet.selectedTraveler,
                                    airlineInput.text,
                                    flightNoInput.text,
                                    depAirportInput.text,
                                    depTimeInput.text,
                                    arrAirportInput.text,
                                    arrTimeInput.text,
                                    confInput.text,
                                    seatInput.text,
                                    notesInput.text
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
