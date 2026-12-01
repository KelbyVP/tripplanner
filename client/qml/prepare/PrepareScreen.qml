pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Pack
import TripPlanner.Prepare

// Brief 22. The Prepare destination: Pack and Readiness under one segmented
// switch. PackScreen.qml stays intact for tst_pack_screen.qml (K1); the
// readiness view below paints the three K5-K7 cards from the engines:
// Prepare.requirementModel, LuggageCalc, and ClimateAdvisory. QML paints;
// C++ composes every string the rows show.
Item {
    id: root

    property string activeSubTab: "pack"
    // K5. The weigh-in answers in the unit the traveler asks in.
    property bool isMetric: true
    // K7. The reason never stands on the screen: the ? marks open this.
    property string whyTitle: ""
    property string whyBody: ""

    readonly property bool showingEmpty: Pack.isEmpty
    readonly property string emptyLine: Pack.emptyLine

    function openWhy(title, body) {
        root.whyTitle = title
        root.whyBody = body
    }

    function closeWhy() {
        root.whyTitle = ""
        root.whyBody = ""
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Persistent Top Segmented Switch: [ Pack ] · [ Readiness ]
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 48

            Row {
                anchors.centerIn: parent
                spacing: 8

                Rectangle {
                    id: packTabBtn
                    objectName: "packTabBtn"
                    width: 110
                    height: 32
                    radius: 16
                    color: root.activeSubTab === "pack" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: "Pack"
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.bold: root.activeSubTab === "pack"
                        color: root.activeSubTab === "pack" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.activeSubTab = "pack"
                    }
                }

                Rectangle {
                    id: readinessTabBtn
                    objectName: "readinessTabBtn"
                    width: 110
                    height: 32
                    radius: 16
                    color: root.activeSubTab === "readiness" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: "Readiness"
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.bold: root.activeSubTab === "readiness"
                        color: root.activeSubTab === "readiness" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.activeSubTab = "readiness"
                    }
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            PackScreen {
                id: packScreen
                anchors.fill: parent
                visible: root.activeSubTab === "pack"
            }

            // Brief 22 K1. The readiness sub-view.
            Item {
                id: readinessContainer
                anchors.fill: parent
                visible: root.activeSubTab === "readiness"

                Text {
                    objectName: "readinessEmpty"
                    anchors.centerIn: parent
                    width: parent.width - 48
                    horizontalAlignment: Text.AlignHCenter
                    visible: Prepare.isEmpty && entryCard.count === 0
                    text: Prepare.emptyLine
                    color: Skin.muted
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                }

                Flickable {
                    id: pageFlick
                    anchors.fill: parent
                    visible: !(Prepare.isEmpty && entryCard.count === 0)
                    contentWidth: width
                    contentHeight: pageColumn.implicitHeight + 2 * Theme.pageMargin
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds

                    Column {
                        id: pageColumn
                        x: Theme.pageMargin
                        y: Theme.pageMargin
                        width: parent.width - 2 * Theme.pageMargin
                        spacing: 12

                        // K3/K7. Entry requirements: one row per country, the
                        // answer on the row, the deadline behind the ?.
                        Item {
                            width: parent.width
                            height: 24

                            Text {
                                anchors.left: parent.left
                                anchors.verticalCenter: parent.verticalCenter
                                text: "Entry"
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(16)
                                font.bold: true
                            }

                            Text {
                                objectName: "entryHelp"
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                text: "?"
                                visible: entryCard.count > 0
                                color: Skin.ink
                                opacity: 0.4
                                font.pixelSize: Theme.sp(16)

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: root.openWhy("Entry", entryCard.firstRowDetails)
                                }
                            }
                        }

                        EntryRequirementsCard {
                            id: entryCard
                            objectName: "entryCard"
                            width: parent.width
                            model: Prepare.requirementModel
                        }

                        // K5. Luggage weigh-in: bars fill left to right, turn
                        // warn at 90 percent and alert when over. The unit
                        // toggle answers in kg or lb.
                        Item {
                            width: parent.width
                            height: 24

                            Text {
                                anchors.left: parent.left
                                anchors.verticalCenter: parent.verticalCenter
                                text: "Luggage"
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(16)
                                font.bold: true
                            }

                            Row {
                                anchors.right: luggageHelp.left
                                anchors.rightMargin: 10
                                anchors.verticalCenter: parent.verticalCenter
                                spacing: 4

                                Rectangle {
                                    objectName: "unitKg"
                                    width: 34
                                    height: 22
                                    radius: 11
                                    color: root.isMetric ? Skin.tabChoiceOn : Skin.tabChoiceOff
                                    border.color: Skin.rule
                                    border.width: 1

                                    Text {
                                        anchors.centerIn: parent
                                        text: "kg"
                                        font.family: Skin.fontSans
                                        font.pixelSize: Theme.sp(12)
                                        color: root.isMetric ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: root.isMetric = true
                                    }
                                }

                                Rectangle {
                                    objectName: "unitLb"
                                    width: 34
                                    height: 22
                                    radius: 11
                                    color: !root.isMetric ? Skin.tabChoiceOn : Skin.tabChoiceOff
                                    border.color: Skin.rule
                                    border.width: 1

                                    Text {
                                        anchors.centerIn: parent
                                        text: "lb"
                                        font.family: Skin.fontSans
                                        font.pixelSize: Theme.sp(12)
                                        color: !root.isMetric ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        onClicked: root.isMetric = false
                                    }
                                }
                            }

                            Text {
                                id: luggageHelp
                                objectName: "luggageHelp"
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                text: "?"
                                color: Skin.ink
                                opacity: 0.4
                                font.pixelSize: Theme.sp(16)

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: root.openWhy("Luggage",
                                        LuggageCalc.bagLabel("checked") + " "
                                        + LuggageCalc.checkedWeight.toFixed(1) + " of "
                                        + LuggageCalc.checkedLimit.toFixed(1) + " kg. "
                                        + LuggageCalc.bagLabel("carryon") + " "
                                        + LuggageCalc.carryOnWeight.toFixed(1) + " of "
                                        + LuggageCalc.carryOnLimit.toFixed(1) + " kg.")
                                }
                            }
                        }

                        LuggageWeighInCard {
                            width: parent.width
                            isMetric: root.isMetric
                        }

                        // K6. Port climate: one card per port call, the band
                        // as the answer, the advisory behind the ?.
                        Item {
                            width: parent.width
                            height: 24

                            Text {
                                anchors.left: parent.left
                                anchors.verticalCenter: parent.verticalCenter
                                text: "Climate"
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(16)
                                font.bold: true
                            }

                            Text {
                                objectName: "climateHelp"
                                anchors.right: parent.right
                                anchors.verticalCenter: parent.verticalCenter
                                text: "?"
                                visible: climateRail.count > 0
                                color: Skin.ink
                                opacity: 0.4
                                font.pixelSize: Theme.sp(16)

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: root.openWhy("Climate", climateRail.firstPortAdvisory)
                                }
                            }
                        }

                        PortClimateRail {
                            id: climateRail
                            objectName: "climateRail"
                            width: parent.width
                            height: 132
                            model: Prepare.portModel
                        }
                    }
                }

                // K7. The one popover. Tap anywhere to close.
                Rectangle {
                    id: why
                    objectName: "readinessWhy"
                    anchors.fill: parent
                    visible: root.whyBody.length > 0
                    color: Skin.kraft
                    opacity: 0.97
                    z: 2

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.closeWhy()
                    }

                    Column {
                        anchors.centerIn: parent
                        width: parent.width - 48
                        spacing: 8

                        Text {
                            objectName: "whyTitle"
                            width: parent.width
                            text: root.whyTitle
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(16)
                            font.bold: true
                        }

                        Text {
                            objectName: "whyBody"
                            width: parent.width
                            text: root.whyBody
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(14)
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }
        }
    }

    // One card per entry requirement row. Country is the answer, the chip is
    // the 2-word condition, the glyph pairs with it (K11), and the details
    // stay behind the section's ?.
    component EntryRequirementsCard: Column {
        id: entryList
        property alias model: reqRows.model
        readonly property int count: reqRows.count
        property string firstRowDetails: ""
        spacing: 6

        Repeater {
            id: reqRows

            delegate: Rectangle {
                id: reqRow
                required property int index
                required property string country
                required property string status
                required property string chip
                required property string details

                objectName: "reqRow" + index
                width: entryList.width
                height: 40
                radius: 8
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Component.onCompleted: {
                    if (index === 0)
                        entryList.firstRowDetails = details
                }

                Text {
                    id: countryText
                    objectName: "reqCountry"
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - 150
                    text: reqRow.country
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }

                Text {
                    id: statusGlyph
                    objectName: "reqGlyph"
                    anchors.right: chipBox.left
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    // K4. Exempt stays quiet: the same calm glyph as valid,
                    // with the chip carrying the condition in words (K11).
                    text: reqRow.status === "action_needed" ? "⚠" : "✓"
                    color: Skin.ink
                    font.pixelSize: Theme.sp(14)
                }

                Rectangle {
                    id: chipBox
                    anchors.right: parent.right
                    anchors.rightMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    width: chipText.implicitWidth + 12
                    height: 22
                    radius: 11
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: chipText
                        objectName: "reqChip"
                        anchors.centerIn: parent
                        text: reqRow.chip
                        color: Skin.navy
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }
                }
            }
        }
    }

    // One bar per bag. The two bags are written out rather than repeated so
    // every binding reads a notifying LuggageCalc property and no weight
    // binding can go stale.
    component LuggageWeighInCard: Column {
        id: luggageList
        property bool isMetric: true
        spacing: 6

        LuggageBarRow {
            width: luggageList.width
            tag: "checked"
            bagName: LuggageCalc.bagLabel("checked")
            weightKg: LuggageCalc.checkedWeight
            limitKg: LuggageCalc.checkedLimit
            isOver: LuggageCalc.isCheckedOver
            isMetric: luggageList.isMetric
        }

        LuggageBarRow {
            width: luggageList.width
            tag: "carryOn"
            bagName: LuggageCalc.bagLabel("carryon")
            weightKg: LuggageCalc.carryOnWeight
            limitKg: LuggageCalc.carryOnLimit
            isOver: LuggageCalc.isCarryOnOver
            isMetric: luggageList.isMetric
        }
    }

    component LuggageBarRow: Rectangle {
        id: barRow
        property string tag: ""
        property string bagName: ""
        property real weightKg: 0
        property real limitKg: 0
        property bool isOver: false
        property bool isMetric: true
        readonly property bool nearLimit: !isOver && limitKg > 0 && weightKg >= 0.9 * limitKg

        objectName: barRow.tag + "Row"
        height: 52
        radius: 8
        color: Skin.card
        border.color: Skin.rule
        border.width: 1

        Text {
            id: bagLabel
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.top: parent.top
            anchors.topMargin: 6
            text: barRow.bagName
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(13)
            elide: Text.ElideRight
            width: parent.width - 90
        }

        // K5. The answer is the weight, in the chosen unit.
        Text {
            objectName: barRow.tag + "Weight"
            anchors.right: overMark.visible ? overMark.left : parent.right
            anchors.rightMargin: overMark.visible ? 6 : 10
            anchors.top: parent.top
            anchors.topMargin: 6
            text: barRow.isMetric
                  ? barRow.weightKg.toFixed(1) + " kg"
                  : LuggageCalc.kgToLbs(barRow.weightKg).toFixed(1) + " lb"
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            font.bold: true
        }

        // K11. Colour never carries the meaning alone: an over bag pairs the
        // alert bar with this mark and the numeral.
        Text {
            id: overMark
            objectName: barRow.tag + "Over"
            anchors.right: parent.right
            anchors.rightMargin: 10
            anchors.top: parent.top
            anchors.topMargin: 6
            visible: barRow.isOver
            text: "!"
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            font.bold: true
        }

        Rectangle {
            id: track
            objectName: barRow.tag + "Track"
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.right: parent.right
            anchors.rightMargin: 10
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 8
            height: 10
            radius: 5
            color: Skin.card
            border.color: Skin.rule
            border.width: 1

            Rectangle {
                id: fill
                objectName: barRow.tag + "Bar"
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                anchors.margins: 1
                radius: 4
                width: Math.max(0, Math.min(1, barRow.limitKg > 0 ? barRow.weightKg / barRow.limitKg : 0)) * (track.width - 2)
                color: barRow.isOver ? Skin.luggageOver
                                     : barRow.nearLimit ? Skin.luggageNear
                                     : Skin.luggageRoomy
            }
        }
    }

    // K6. The port call rail: name, the October band as the answer, a rain or
    // wind badge, and the first two recommended layers as chips.
    component PortClimateRail: ListView {
        id: railView
        property string firstPortAdvisory: ""
        orientation: ListView.Horizontal
        spacing: 8
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        delegate: Rectangle {
            id: climateCard
            required property int index
            required property string portName
            required property string country

            readonly property var climate: ClimateAdvisory.climateForPort(portName)
            readonly property var layers: ClimateAdvisory.recommendedLayers(portName)

            objectName: "climateCard" + index
            width: 128
            height: railView.height
            radius: 8
            color: Skin.card
            border.color: Skin.rule
            border.width: 1

            Component.onCompleted: {
                if (index === 0)
                    railView.firstPortAdvisory = climate.advisoryText
            }

            Column {
                anchors.fill: parent
                anchors.margins: 8
                spacing: 4

                Text {
                    width: parent.width
                    text: climateCard.portName
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                    font.bold: true
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }

                Text {
                    objectName: "portTemps"
                    width: parent.width
                    text: climateCard.climate.tempMinC + "°–" + climateCard.climate.tempMaxC + "°C"
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(15)
                    font.bold: true
                }

                Text {
                    objectName: "portBadge"
                    width: parent.width
                    text: climateCard.climate.rainProbabilityPct >= 50
                          ? "🌧 " + climateCard.climate.rainProbabilityPct + "%"
                          : climateCard.climate.windSpeedKmh > 20
                            ? "💨 " + climateCard.climate.windSpeedKmh + " km/h"
                            : "☀ " + climateCard.climate.rainProbabilityPct + "%"
                    color: Skin.navy
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                }

                Row {
                    spacing: 4

                    Repeater {
                        model: climateCard.layers.slice(0, 2)

                        delegate: Rectangle {
                            id: layerChip
                            required property int index
                            required property string modelData

                            objectName: "layerChip" + index
                            width: chipLabel.implicitWidth + 10
                            height: 18
                            radius: 9
                            color: Skin.card
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                id: chipLabel
                                objectName: "chipLabel"
                                anchors.centerIn: parent
                                text: layerChip.modelData
                                color: Skin.navy
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(10)
                            }
                        }
                    }
                }
            }
        }
    }
}
