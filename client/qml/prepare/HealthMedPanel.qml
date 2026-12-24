pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Prepare

Flickable {
    id: panel
    objectName: "healthMedPanel"
    contentWidth: width
    contentHeight: contentColumn.implicitHeight + 2 * Theme.pageMargin
    clip: true
    boundsBehavior: Flickable.StopAtBounds

    property int draftDailyDoses: 1
    property int draftIntervalHours: 24
    property bool draftCritical: false
    property bool draftFridge: false
    property bool draftSharps: false
    property bool draftControlled: false
    property bool draftShareTrip: Prepare.emergencyShareTrip

    Column {
        id: contentColumn
        readonly property real colWidth: Math.min(panel.width, Theme.contentMaxWidth) - 2 * Theme.pageMargin
        x: Math.round((panel.width - colWidth) / 2)
        y: Theme.pageMargin
        width: colWidth
        spacing: 12

        // Fixed prescriber advisory banner
        Rectangle {
            width: parent.width
            height: prescriberText.implicitHeight + 16
            radius: 8
            color: Skin.card
            border.color: Skin.rule
            border.width: 1

            Text {
                id: prescriberText
                objectName: "medPrescriberBanner"
                anchors.centerIn: parent
                width: parent.width - 20
                text: Prepare.medPrescriberLine
                color: Skin.penRed
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
                font.bold: true
                wrapMode: Text.WordWrap
            }
        }

        Item {
            width: parent.width
            height: Math.max(32, Math.ceil(Theme.sp(26)))

            Text {
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                text: Prepare.medHeaderLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(16)
                font.bold: true
            }

            Rectangle {
                objectName: "medExportBtn"
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                width: exportLbl.implicitWidth + 16
                height: Math.max(30, Math.ceil(Theme.sp(24)))
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Text {
                    id: exportLbl
                    anchors.centerIn: parent
                    text: Prepare.medExportLabel
                    color: Skin.navy
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    font.bold: true
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: Prepare.exportMedPlanHtml()
                }
            }
        }

        Text {
            objectName: "medExportStatusText"
            width: parent.width
            visible: Prepare.medExportStatusLine.length > 0
            text: Prepare.medExportStatusLine
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(11)
            wrapMode: Text.WordWrap
        }

        // Add medication form
        Rectangle {
            width: parent.width
            height: medFormCol.implicitHeight + 20
            radius: 8
            color: Skin.card
            border.color: Skin.rule
            border.width: 1

            Column {
                id: medFormCol
                anchors.centerIn: parent
                width: parent.width - 20
                spacing: 8

                Item {
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: parent.width * 0.56
                        radius: 6
                        color: Skin.kraft
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            visible: medNameIn.text.length === 0
                            text: Prepare.medNamePlaceholder
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        TextInput {
                            id: medNameIn
                            objectName: "medNameInput"
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            clip: true
                        }
                    }

                    Rectangle {
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: parent.width * 0.41
                        radius: 6
                        color: Skin.kraft
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            visible: medDoseIn.text.length === 0
                            text: Prepare.medDosePlaceholder
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        TextInput {
                            id: medDoseIn
                            objectName: "medDoseInput"
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            clip: true
                        }
                    }
                }

                Item {
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: 100
                        radius: 6
                        color: Skin.kraft
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            visible: medOnHandIn.text.length === 0
                            text: Prepare.medOnHandPlaceholder
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }

                        TextInput {
                            id: medOnHandIn
                            objectName: "medOnHandInput"
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            clip: true
                        }
                    }

                    Row {
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 6

                        Repeater {
                            model: [1, 2, 3]
                            delegate: Rectangle {
                                id: doseFreqBtn
                                required property int modelData
                                width: Math.max(36, Math.ceil(Theme.sp(28)))
                                height: Math.max(28, Math.ceil(Theme.sp(22)))
                                radius: 6
                                color: panel.draftDailyDoses === doseFreqBtn.modelData
                                    ? Skin.tabChoiceOn : Skin.tabChoiceOff
                                border.color: Skin.rule
                                border.width: 1

                                Text {
                                    anchors.centerIn: parent
                                    text: String(doseFreqBtn.modelData) + "x"
                                    color: panel.draftDailyDoses === doseFreqBtn.modelData
                                        ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                                    font.family: Skin.fontSans
                                    font.pixelSize: Theme.sp(11)
                                }

                                MouseArea {
                                    anchors.fill: parent
                                    onClicked: {
                                        panel.draftDailyDoses = doseFreqBtn.modelData
                                        panel.draftIntervalHours = Math.round(24 / doseFreqBtn.modelData)
                                    }
                                }
                            }
                        }
                    }
                }

                Flow {
                    width: parent.width
                    spacing: 6

                    Rectangle {
                        objectName: "medCriticalToggle"
                        width: critLbl.implicitWidth + 14
                        height: Math.max(28, Math.ceil(Theme.sp(22)))
                        radius: 12
                        color: panel.draftCritical ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1
                        Text {
                            id: critLbl
                            anchors.centerIn: parent
                            text: Prepare.medCriticalLabel
                            color: panel.draftCritical ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: panel.draftCritical = !panel.draftCritical
                        }
                    }

                    Rectangle {
                        objectName: "medFridgeToggle"
                        width: fridgeLbl.implicitWidth + 14
                        height: Math.max(28, Math.ceil(Theme.sp(22)))
                        radius: 12
                        color: panel.draftFridge ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1
                        Text {
                            id: fridgeLbl
                            anchors.centerIn: parent
                            text: Prepare.medFridgeLabel
                            color: panel.draftFridge ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: panel.draftFridge = !panel.draftFridge
                        }
                    }

                    Rectangle {
                        objectName: "medSharpsToggle"
                        width: sharpsLbl.implicitWidth + 14
                        height: Math.max(28, Math.ceil(Theme.sp(22)))
                        radius: 12
                        color: panel.draftSharps ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1
                        Text {
                            id: sharpsLbl
                            anchors.centerIn: parent
                            text: Prepare.medSharpsLabel
                            color: panel.draftSharps ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: panel.draftSharps = !panel.draftSharps
                        }
                    }

                    Rectangle {
                        objectName: "medControlledToggle"
                        width: ctrlLbl.implicitWidth + 14
                        height: Math.max(28, Math.ceil(Theme.sp(22)))
                        radius: 12
                        color: panel.draftControlled ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1
                        Text {
                            id: ctrlLbl
                            anchors.centerIn: parent
                            text: Prepare.medControlledLabel
                            color: panel.draftControlled ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: panel.draftControlled = !panel.draftControlled
                        }
                    }
                }

                Rectangle {
                    objectName: "medAddBtn"
                    width: parent.width
                    height: Math.max(34, Math.ceil(Theme.sp(28)))
                    radius: 6
                    color: Skin.actionButtonOn
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: Prepare.medAddLabel
                        color: Skin.actionButtonOnText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: true
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            if (medNameIn.text.trim().length > 0) {
                                var countVal = parseInt(medOnHandIn.text, 10)
                                if (isNaN(countVal))
                                    countVal = 0
                                Prepare.addMedItem(medNameIn.text,
                                                   medDoseIn.text,
                                                   panel.draftDailyDoses,
                                                   panel.draftIntervalHours,
                                                   panel.draftCritical,
                                                   countVal,
                                                   panel.draftFridge,
                                                   panel.draftSharps,
                                                   panel.draftControlled)
                                medNameIn.text = ""
                                medDoseIn.text = ""
                                medOnHandIn.text = ""
                            }
                        }
                    }
                }
            }
        }

        Text {
            objectName: "medEmptyText"
            width: parent.width
            visible: Prepare.medItems.length === 0
            text: Prepare.medEmptyLine
            color: Skin.muted
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(13)
        }

        Repeater {
            model: Prepare.medItems
            delegate: Rectangle {
                id: medCard
                required property int index
                required property var modelData

                objectName: "medCard" + index
                width: contentColumn.width
                height: medInner.implicitHeight + 16
                radius: 8
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Column {
                    id: medInner
                    anchors.left: parent.left
                    anchors.leftMargin: 10
                    anchors.right: medRemBtn.left
                    anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 4

                    Text {
                        width: parent.width
                        text: String(medCard.modelData.titleLine)
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.bold: true
                        wrapMode: Text.WordWrap
                    }

                    Text {
                        width: parent.width
                        text: String(medCard.modelData.supplyLine)
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }

                    Text {
                        width: parent.width
                        visible: String(medCard.modelData.alertLine).length > 0
                        text: String(medCard.modelData.alertLine)
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        wrapMode: Text.WordWrap
                    }
                }

                Rectangle {
                    id: medRemBtn
                    anchors.right: parent.right
                    anchors.rightMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    width: medRemLbl.implicitWidth + 12
                    height: Math.max(28, Math.ceil(Theme.sp(22)))
                    radius: 6
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: medRemLbl
                        anchors.centerIn: parent
                        text: Prepare.removeActionLabel
                        color: Skin.penRed
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(10)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Prepare.removeMedItem(String(medCard.modelData.id))
                    }
                }
            }
        }

        // Ship-clock dosing schedule
        Column {
            width: parent.width
            spacing: 6
            visible: Prepare.medScheduleRows.length > 0

            Text {
                width: parent.width
                text: Prepare.medScheduleHeaderLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(15)
                font.bold: true
            }

            Repeater {
                model: Prepare.medScheduleRows
                delegate: Rectangle {
                    id: schedRow
                    required property var modelData
                    width: contentColumn.width
                    height: schedCol.implicitHeight + 14
                    radius: 8
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Column {
                        id: schedCol
                        anchors.centerIn: parent
                        width: parent.width - 20
                        spacing: 3

                        Text {
                            width: parent.width
                            text: String(schedRow.modelData.headline)
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            font.bold: true
                        }

                        Text {
                            width: parent.width
                            text: String(schedRow.modelData.scheduleLine)
                            color: Boolean(schedRow.modelData.conflictFlag)
                                ? Skin.emergencyDialOn : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            visible: String(schedRow.modelData.advisoryLine).length > 0
                            text: String(schedRow.modelData.advisoryLine)
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }
        }

        // Safety checklist
        Column {
            width: parent.width
            spacing: 6
            visible: Prepare.medChecklistLines.length > 0

            Text {
                width: parent.width
                text: Prepare.medChecklistHeaderLabel
                color: Skin.ink
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(15)
                font.bold: true
            }

            Repeater {
                model: Prepare.medChecklistLines
                delegate: Rectangle {
                    id: checkItem
                    required property string modelData
                    width: contentColumn.width
                    height: checkText.implicitHeight + 14
                    radius: 6
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: checkText
                        anchors.centerIn: parent
                        width: parent.width - 20
                        text: checkItem.modelData
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }

        // Emergency Card
        Text {
            width: parent.width
            text: Prepare.medEmergencyHeaderLabel
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(15)
            font.bold: true
        }

        Rectangle {
            width: parent.width
            height: emCol.implicitHeight + 20
            radius: 8
            color: Skin.card
            border.color: Skin.rule
            border.width: 1

            Column {
                id: emCol
                anchors.centerIn: parent
                width: parent.width - 20
                spacing: 8

                Rectangle {
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 6
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        visible: bloodIn.text.length === 0
                        text: Prepare.emergencyBloodPlaceholder
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }
                    TextInput {
                        id: bloodIn
                        objectName: "emergencyBloodInput"
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        verticalAlignment: TextInput.AlignVCenter
                        text: Prepare.emergencyBloodType
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        clip: true
                    }
                }

                Rectangle {
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 6
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        visible: allergyIn.text.length === 0
                        text: Prepare.emergencyAllergiesPlaceholder
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }
                    TextInput {
                        id: allergyIn
                        objectName: "emergencyAllergiesInput"
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        verticalAlignment: TextInput.AlignVCenter
                        text: Prepare.emergencyAllergies
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        clip: true
                    }
                }

                Rectangle {
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 6
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        visible: condIn.text.length === 0
                        text: Prepare.emergencyConditionsPlaceholder
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }
                    TextInput {
                        id: condIn
                        objectName: "emergencyConditionsInput"
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        verticalAlignment: TextInput.AlignVCenter
                        text: Prepare.emergencyConditions
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        clip: true
                    }
                }

                Rectangle {
                    width: parent.width
                    height: Math.max(32, Math.ceil(Theme.sp(26)))
                    radius: 6
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1
                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        visible: contactIn.text.length === 0
                        text: Prepare.emergencyContactPlaceholder
                        color: Skin.muted
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }
                    TextInput {
                        id: contactIn
                        objectName: "emergencyContactInput"
                        anchors.fill: parent
                        anchors.leftMargin: 8
                        anchors.rightMargin: 8
                        verticalAlignment: TextInput.AlignVCenter
                        text: Prepare.emergencyContact
                        color: Skin.ink
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        clip: true
                    }
                }

                Rectangle {
                    objectName: "emergencyShareToggle"
                    width: shareLbl.implicitWidth + 20
                    height: Math.max(30, Math.ceil(Theme.sp(24)))
                    radius: 14
                    color: panel.draftShareTrip ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: shareLbl
                        anchors.centerIn: parent
                        text: Prepare.emergencyShareLabel
                        color: panel.draftShareTrip ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: panel.draftShareTrip = !panel.draftShareTrip
                    }
                }

                Rectangle {
                    objectName: "emergencySaveBtn"
                    width: parent.width
                    height: Math.max(34, Math.ceil(Theme.sp(28)))
                    radius: 6
                    color: Skin.actionButtonOn
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: Prepare.emergencySaveLabel
                        color: Skin.actionButtonOnText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: true
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Prepare.saveEmergencyCard(bloodIn.text,
                                                             allergyIn.text,
                                                             condIn.text,
                                                             contactIn.text,
                                                             panel.draftShareTrip)
                    }
                }
            }
        }
    }
}
