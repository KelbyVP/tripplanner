pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Pack
import TripPlanner.Prepare

// Brief 22. The Prepare destination: Pack and Readiness under one segmented
// switch. PackScreen.qml stays intact for tst_pack_screen.qml (K1); the
// readiness view below paints the three cards from Prepare.
// QML paints; C++ composes the strings the rows show.
Item {
    id: root

    property string activeSubTab: "pack"
    property bool isMetric: true
    property string whyTitle: ""
    property string whyBody: ""

    Binding {
        target: Prepare
        property: "metric"
        value: root.isMetric
    }

    Component.onDestruction: Prepare.metric = true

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
                    width: Math.min(parent.width, Theme.contentMaxWidth) - 48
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
                        readonly property real colWidth: Math.min(pageFlick.width, Theme.contentMaxWidth) - 2 * Theme.pageMargin
                        x: Math.round((pageFlick.width - colWidth) / 2)
                        y: Theme.pageMargin
                        width: colWidth
                        spacing: 12

                        Item {
                            z: 1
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

                        RequirementList {
                            id: entryCard
                            objectName: "entryCard"
                            width: parent.width
                            model: Prepare.requirementModel
                            onExplainRequested: function (title, body) { root.openWhy(title, body) }
                        }

                        LuggagePanel {
                            width: parent.width
                            isMetric: root.isMetric
                            onMetricChosen: function (metric) { root.isMetric = metric }
                            onExplain: function (title, body) { root.openWhy(title, body) }
                        }

                        Item {
                            z: 1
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
                WhySheet {
                    objectName: "readinessWhy"
                    anchors.fill: parent
                    sheetTitle: root.whyTitle
                    sheetBody: root.whyBody
                    onCloseRequested: root.closeWhy()
                }
            }
        }
    }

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

            objectName: "climateCard" + index
            width: 128
            height: railView.height
            radius: 8
            color: Skin.card
            border.color: Skin.rule
            border.width: 1

            Component.onCompleted: {
                if (index === 0)
                    railView.firstPortAdvisory = Prepare.climateAdvisoryText(portName)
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
                    text: Prepare.climateTempLine(climateCard.portName)
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(15)
                    font.bold: true
                }

                Text {
                    objectName: "portBadge"
                    width: parent.width
                    text: Prepare.climateBadgeText(climateCard.portName)
                    color: Skin.navy
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                }

                Row {
                    spacing: 4

                    Repeater {
                        model: Prepare.climateLayers(climateCard.portName).slice(0, 2)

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

            MouseArea {
                objectName: "climateCardTap" + climateCard.index
                anchors.fill: parent
                onClicked: root.openWhy(climateCard.portName,
                                        Prepare.climateAdvisoryText(climateCard.portName))
            }
        }
    }
}
