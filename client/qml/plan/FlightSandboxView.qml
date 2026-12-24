pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Plan

Item {
    id: view
    objectName: "flightSandboxView"

    property bool disembarkMode: false
    property int daysBeforeEmbark: 1

    Rectangle {
        anchors.fill: parent
        color: Skin.kraft
    }

    JournalGrain {
        anchors.fill: parent
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: width
        contentHeight: mainCol.implicitHeight + Theme.sp(32)
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: mainCol
            width: Math.min(flick.width, Theme.contentMaxWidth) - 2 * Theme.pageInset
            anchors.horizontalCenter: parent.horizontalCenter
            y: Theme.sp(12)
            spacing: Theme.sp(10)

            Text {
                Layout.fillWidth: true
                text: Plan.flightSandboxTitle
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(20)
                font.weight: Font.Bold
                wrapMode: Text.WordWrap
            }

            Rectangle {
                objectName: "flightBestSummaryCard"
                Layout.fillWidth: true
                Layout.preferredHeight: bestSummaryText.implicitHeight + 20
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Text {
                    id: bestSummaryText
                    objectName: "flightBestOptionSummary"
                    anchors.fill: parent
                    anchors.margins: 10
                    text: Plan.bestOptionSummaryLine
                    color: Skin.navy
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                }
            }

            Flow {
                Layout.fillWidth: true
                spacing: Theme.sp(8)

                Rectangle {
                    objectName: "flightEmbarkModeChip"
                    width: embarkModeText.implicitWidth + 20
                    height: Math.max(32, Math.ceil(Theme.sp(28)))
                    radius: 16
                    color: !view.disembarkMode ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: embarkModeText
                        anchors.centerIn: parent
                        text: Plan.flightEmbarkModeLabel
                        color: !view.disembarkMode ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: view.disembarkMode = false
                    }
                }

                Rectangle {
                    objectName: "flightReturnModeChip"
                    width: returnModeText.implicitWidth + 20
                    height: Math.max(32, Math.ceil(Theme.sp(28)))
                    radius: 16
                    color: view.disembarkMode ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: returnModeText
                        anchors.centerIn: parent
                        text: Plan.flightReturnModeLabel
                        color: view.disembarkMode ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: view.disembarkMode = true
                    }
                }
            }

            Flow {
                visible: !view.disembarkMode
                Layout.fillWidth: true
                spacing: Theme.sp(8)

                Rectangle {
                    objectName: "flightSameDayChip"
                    width: sameDayText.implicitWidth + 18
                    height: Math.max(30, Math.ceil(Theme.sp(26)))
                    radius: 4
                    color: view.daysBeforeEmbark === 0 ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: sameDayText
                        anchors.centerIn: parent
                        text: Plan.flightSameDayLabel
                        color: view.daysBeforeEmbark === 0 ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: view.daysBeforeEmbark = 0
                    }
                }

                Rectangle {
                    objectName: "flightOneDayEarlyChip"
                    width: oneDayEarlyText.implicitWidth + 18
                    height: Math.max(30, Math.ceil(Theme.sp(26)))
                    radius: 4
                    color: view.daysBeforeEmbark === 1 ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: oneDayEarlyText
                        anchors.centerIn: parent
                        text: Plan.flightOneDayEarlyLabel
                        color: view.daysBeforeEmbark === 1 ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: view.daysBeforeEmbark = 1
                    }
                }

                Rectangle {
                    objectName: "flightTwoDaysEarlyChip"
                    width: twoDaysEarlyText.implicitWidth + 18
                    height: Math.max(30, Math.ceil(Theme.sp(26)))
                    radius: 4
                    color: view.daysBeforeEmbark === 2 ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: twoDaysEarlyText
                        anchors.centerIn: parent
                        text: Plan.flightTwoDaysEarlyLabel
                        color: view.daysBeforeEmbark === 2 ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: view.daysBeforeEmbark = 2
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.sp(8)

                TextField {
                    id: optionLabelField
                    objectName: "flightLabelInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.flightLabelPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: airlineField
                    objectName: "flightAirlineInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.flightAirlinePlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: routeField
                    objectName: "flightRouteInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.flightRoutePlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.sp(8)

                TextField {
                    id: priceField
                    objectName: "flightPriceInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.flightPricePlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: hotelField
                    objectName: "flightHotelInput"
                    visible: !view.disembarkMode
                    Layout.fillWidth: true
                    placeholderText: Plan.flightHotelPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: stopsField
                    objectName: "flightStopsInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.flightStopsPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: layoverField
                    objectName: "flightLayoverInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.flightLayoverPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.sp(8)

                TextField {
                    id: flightHourField
                    objectName: "flightHourInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.flightArrivalHourPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: shipHourField
                    objectName: "flightDeadlineInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.flightDeadlineHourPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                Rectangle {
                    objectName: "flightSaveOptionButton"
                    Layout.preferredWidth: saveOptText.implicitWidth + 22
                    Layout.preferredHeight: Math.max(36, Math.ceil(Theme.sp(32)))
                    radius: 4
                    color: Skin.navy

                    Text {
                        id: saveOptText
                        anchors.centerIn: parent
                        text: Plan.flightAddOptionLabel
                        color: Skin.frame
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            var price = Number(priceField.text) || 0
                            var hotel = Number(hotelField.text) || 0
                            var stops = parseInt(stopsField.text, 10) || 0
                            var layover = parseInt(layoverField.text, 10) || 0
                            var fltHr = flightHourField.text.length > 0
                                ? Number(flightHourField.text)
                                : (view.disembarkMode ? 13.0 : 12.0)
                            var shpHr = shipHourField.text.length > 0
                                ? Number(shipHourField.text)
                                : (view.disembarkMode ? 7.0 : 16.0)
                            var saved = Plan.saveFlightOption("",
                                                              optionLabelField.text,
                                                              airlineField.text,
                                                              routeField.text,
                                                              price,
                                                              stops,
                                                              layover,
                                                              view.disembarkMode ? 0 : view.daysBeforeEmbark,
                                                              fltHr,
                                                              shpHr,
                                                              hotel,
                                                              view.disembarkMode,
                                                              fltHr,
                                                              shpHr)
                            if (saved.length > 0)
                                optionLabelField.text = ""
                        }
                    }
                }
            }

            ListView {
                id: optionsList
                objectName: "flightOptionsList"
                visible: Plan.flightOptionsCount > 0
                Layout.fillWidth: true
                Layout.preferredHeight: contentHeight
                interactive: false
                spacing: Theme.sp(8)
                model: Plan.flightOptions

                delegate: Rectangle {
                    id: optRow
                    required property string optionId
                    required property string label
                    required property string airline
                    required property string route
                    required property string effectiveCostLine
                    required property string riskLevel
                    required property string riskDetailLine
                    required property bool isLowRisk
                    required property bool isHighRisk

                    width: optionsList.width
                    height: Math.max(Theme.sp(72), optCol.implicitHeight + 20)
                    radius: 6
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Column {
                        id: optCol
                        anchors.left: parent.left
                        anchors.right: removeOptTap.left
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: 10
                        spacing: 4

                        Row {
                            spacing: 8

                            Rectangle {
                                width: riskBadgeText.implicitWidth + 14
                                height: Math.max(22, Math.ceil(Theme.sp(20)))
                                radius: 4
                                color: optRow.isHighRisk
                                    ? Skin.luggageOver
                                    : (optRow.isLowRisk ? Skin.luggageRoomy : Skin.luggageNear)

                                Text {
                                    id: riskBadgeText
                                    anchors.centerIn: parent
                                    text: optRow.riskLevel
                                    color: Skin.frame
                                    font.family: Skin.fontSans
                                    font.pixelSize: Theme.sp(11)
                                    font.weight: Font.Bold
                                }
                            }

                            Text {
                                anchors.verticalCenter: parent.verticalCenter
                                text: optRow.effectiveCostLine
                                color: Skin.navy
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(13)
                                font.weight: Font.Bold
                            }
                        }

                        Text {
                            width: parent.width
                            text: optRow.label
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(14)
                            font.weight: Font.DemiBold
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: optRow.riskDetailLine
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            wrapMode: Text.WordWrap
                        }
                    }

                    Text {
                        id: removeOptTap
                        anchors.right: parent.right
                        anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        text: Plan.deleteActionLabel
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.weight: Font.DemiBold

                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -4
                            onClicked: Plan.removeFlightOption(optRow.optionId)
                        }
                    }
                }
            }
        }
    }
}
