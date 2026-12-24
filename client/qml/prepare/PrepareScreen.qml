pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Pack
import TripPlanner.Prepare

// Brief 22. The Prepare destination: Pack, Readiness, Tasks, Health, and Wardrobe
// under one segmented switch. PackScreen.qml stays intact for tst_pack_screen.qml.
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

        // Persistent Top Segmented Switch: [ Pack ] · [ Readiness ] · [ Tasks ] · [ Health ] · [ Wardrobe ]
        Item {
            id: subTabBar
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(48, Math.ceil(Theme.sp(38)))

            RowLayout {
                id: tabRow
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 8
                spacing: 4

                Rectangle {
                    id: packTabBtn
                    objectName: "packTabBtn"
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 16
                    color: root.activeSubTab === "pack" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: packTabLbl
                        anchors.centerIn: parent
                        width: parent.width - 6
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                        text: Prepare.packTabLabel
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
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
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 16
                    color: root.activeSubTab === "readiness" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: readinessTabLbl
                        anchors.centerIn: parent
                        width: parent.width - 6
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                        text: Prepare.readinessTabLabel
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: root.activeSubTab === "readiness"
                        color: root.activeSubTab === "readiness" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.activeSubTab = "readiness"
                    }
                }

                Rectangle {
                    id: tasksTabBtn
                    objectName: "tasksTabBtn"
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 16
                    color: root.activeSubTab === "tasks" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: tasksTabLbl
                        anchors.centerIn: parent
                        width: parent.width - 6
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                        text: Prepare.tasksTabLabel
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: root.activeSubTab === "tasks"
                        color: root.activeSubTab === "tasks" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.activeSubTab = "tasks"
                    }
                }

                Rectangle {
                    id: healthTabBtn
                    objectName: "healthTabBtn"
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 16
                    color: root.activeSubTab === "health" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: healthTabLbl
                        anchors.centerIn: parent
                        width: parent.width - 6
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                        text: Prepare.healthTabLabel
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: root.activeSubTab === "health"
                        color: root.activeSubTab === "health" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.activeSubTab = "health"
                    }
                }

                Rectangle {
                    id: wardrobeTabBtn
                    objectName: "wardrobeTabBtn"
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 16
                    color: root.activeSubTab === "wardrobe" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: wardrobeTabLbl
                        anchors.centerIn: parent
                        width: parent.width - 6
                        horizontalAlignment: Text.AlignHCenter
                        elide: Text.ElideRight
                        text: Prepare.wardrobeTabLabel
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: root.activeSubTab === "wardrobe"
                        color: root.activeSubTab === "wardrobe" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.activeSubTab = "wardrobe"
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

            TasksVaultPanel {
                id: tasksPanel
                anchors.fill: parent
                visible: root.activeSubTab === "tasks"
            }

            HealthMedPanel {
                id: healthPanel
                anchors.fill: parent
                visible: root.activeSubTab === "health"
            }

            WardrobePanel {
                id: wardrobePanel
                anchors.fill: parent
                visible: root.activeSubTab === "wardrobe"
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
                            height: Math.max(24, Math.ceil(Theme.sp(22)))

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

                        Rectangle {
                            objectName: "travelerReadinessStrip"
                            width: parent.width
                            height: travelerSummaryText.implicitHeight + 14
                            visible: Prepare.travelerReadinessSummary.length > 0
                            radius: 8
                            color: Skin.card
                            border.color: Skin.rule
                            border.width: 1

                            Text {
                                id: travelerSummaryText
                                objectName: "travelerReadinessSummaryText"
                                anchors.centerIn: parent
                                width: parent.width - 20
                                text: Prepare.travelerReadinessSummary
                                color: Skin.ink
                                font.family: Skin.fontSans
                                font.pixelSize: Theme.sp(13)
                                font.bold: true
                            }

                            MouseArea {
                                anchors.fill: parent
                                onClicked: root.openWhy(Prepare.sourceCitationTitle,
                                                        Prepare.travelerReadinessDetails)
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
                            height: Math.max(24, Math.ceil(Theme.sp(22)))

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
                            height: Math.max(132, Math.ceil(Theme.sp(116)))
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
            width: Math.max(128, Math.ceil(Theme.sp(112)))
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
                            height: Math.max(18, Math.ceil(Theme.sp(16)))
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
