pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import TripPlanner.Skin
import TripPlanner.Plan

Item {
    id: view
    objectName: "cabinScorerView"

    property string chosenShip: "Norwegian Escape"
    property string chosenZone: "mid"
    property string chosenSide: "port"
    property string chosenCategory: "balcony"
    property bool hasConnectingDoor: false
    property bool adjoiningWithGroup: false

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
                text: Plan.cabinScorerTitle
                color: Skin.ink
                font.family: Skin.fontSerif
                font.pixelSize: Theme.sp(20)
                font.weight: Font.Bold
                wrapMode: Text.WordWrap
            }

            Rectangle {
                objectName: "cabinComparisonSummaryCard"
                Layout.fillWidth: true
                Layout.preferredHeight: comparisonText.implicitHeight + 20
                radius: 6
                color: Skin.card
                border.color: Skin.rule
                border.width: 1

                Text {
                    id: comparisonText
                    objectName: "cabinComparisonSummary"
                    anchors.fill: parent
                    anchors.margins: 10
                    text: Plan.cabinComparisonSummaryLine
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

                Repeater {
                    model: Plan.supportedCruiseShips

                    delegate: Rectangle {
                        id: shipChip
                        required property string modelData
                        width: shipChipLabel.implicitWidth + 20
                        height: Math.max(32, Math.ceil(Theme.sp(28)))
                        radius: 16
                        color: view.chosenShip === shipChip.modelData
                            ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: shipChipLabel
                            anchors.centerIn: parent
                            text: shipChip.modelData
                            color: view.chosenShip === shipChip.modelData
                                ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            font.weight: Font.DemiBold
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: view.chosenShip = shipChip.modelData
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.sp(8)

                TextField {
                    id: cabinNumInput
                    objectName: "cabinScorerNumberInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.cabinNumberPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }

                TextField {
                    id: cabinDeckInput
                    objectName: "cabinScorerDeckInput"
                    Layout.fillWidth: true
                    placeholderText: Plan.cabinDeckPlaceholder
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                }
            }

            Flow {
                Layout.fillWidth: true
                spacing: Theme.sp(6)

                Repeater {
                    model: Plan.cabinZoneOptions

                    delegate: Rectangle {
                        id: zoneChip
                        required property var modelData
                        width: zoneText.implicitWidth + 16
                        height: Math.max(30, Math.ceil(Theme.sp(26)))
                        radius: 4
                        color: view.chosenZone === zoneChip.modelData.code
                            ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: zoneText
                            anchors.centerIn: parent
                            text: zoneChip.modelData.label
                            color: view.chosenZone === zoneChip.modelData.code
                                ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: view.chosenZone = zoneChip.modelData.code
                        }
                    }
                }
            }

            Flow {
                Layout.fillWidth: true
                spacing: Theme.sp(6)

                Repeater {
                    model: Plan.cabinCategoryOptions

                    delegate: Rectangle {
                        id: catChip
                        required property var modelData
                        width: catText.implicitWidth + 16
                        height: Math.max(30, Math.ceil(Theme.sp(26)))
                        radius: 4
                        color: view.chosenCategory === catChip.modelData.code
                            ? Skin.tabChoiceOn : Skin.tabChoiceOff
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: catText
                            anchors.centerIn: parent
                            text: catChip.modelData.label
                            color: view.chosenCategory === catChip.modelData.code
                                ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: view.chosenCategory = catChip.modelData.code
                        }
                    }
                }

                Repeater {
                    model: Plan.cabinSideOptions

                    delegate: Rectangle {
                        id: sideChip
                        required property var modelData
                        width: sideText.implicitWidth + 16
                        height: Math.max(30, Math.ceil(Theme.sp(26)))
                        radius: 4
                        color: view.chosenSide === sideChip.modelData.code
                            ? Skin.actionButtonOn : Skin.actionButtonOff
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: sideText
                            anchors.centerIn: parent
                            text: sideChip.modelData.label
                            color: view.chosenSide === sideChip.modelData.code
                                ? Skin.actionButtonOnText : Skin.actionButtonOffText
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: view.chosenSide = sideChip.modelData.code
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.sp(8)

                Rectangle {
                    objectName: "cabinConnectingToggle"
                    width: connText.implicitWidth + 18
                    height: Math.max(32, Math.ceil(Theme.sp(28)))
                    radius: 4
                    color: view.hasConnectingDoor ? Skin.actionButtonOn : Skin.actionButtonOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: connText
                        anchors.centerIn: parent
                        text: Plan.cabinConnectingLabel
                        color: view.hasConnectingDoor ? Skin.actionButtonOnText : Skin.actionButtonOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: view.hasConnectingDoor = !view.hasConnectingDoor
                    }
                }

                Rectangle {
                    objectName: "cabinAdjoiningGroupToggle"
                    visible: view.hasConnectingDoor
                    width: adjText.implicitWidth + 18
                    height: Math.max(32, Math.ceil(Theme.sp(28)))
                    radius: 4
                    color: view.adjoiningWithGroup ? Skin.actionButtonOn : Skin.actionButtonOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: adjText
                        anchors.centerIn: parent
                        text: Plan.cabinAdjoiningGroupLabel
                        color: view.adjoiningWithGroup ? Skin.actionButtonOnText : Skin.actionButtonOffText
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: view.adjoiningWithGroup = !view.adjoiningWithGroup
                    }
                }

                Item {
                    Layout.fillWidth: true
                }

                Rectangle {
                    objectName: "cabinScoreSaveButton"
                    Layout.preferredWidth: scoreSaveText.implicitWidth + 22
                    Layout.preferredHeight: Math.max(36, Math.ceil(Theme.sp(32)))
                    radius: 4
                    color: Skin.navy

                    Text {
                        id: scoreSaveText
                        anchors.centerIn: parent
                        text: Plan.cabinScoreButtonLabel
                        color: Skin.frame
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        font.weight: Font.DemiBold
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            var deckNum = parseInt(cabinDeckInput.text, 10) || 12
                            var saved = Plan.saveCabinCandidate("",
                                                                view.chosenShip,
                                                                cabinNumInput.text,
                                                                deckNum,
                                                                view.chosenZone,
                                                                view.chosenSide,
                                                                view.chosenCategory,
                                                                view.hasConnectingDoor,
                                                                view.adjoiningWithGroup)
                            if (saved.length > 0)
                                cabinNumInput.text = ""
                        }
                    }
                }
            }

            ListView {
                id: candidatesList
                objectName: "cabinCandidatesList"
                visible: Plan.cabinCandidatesCount > 0
                Layout.fillWidth: true
                Layout.preferredHeight: contentHeight
                interactive: false
                spacing: Theme.sp(8)
                model: Plan.cabinCandidates

                delegate: Rectangle {
                    id: cabRow
                    required property string candidateId
                    required property int score
                    required property string scoreBadgeLine
                    required property string headlineLine
                    required property string verticalNoiseLine
                    required property string motionLine
                    required property string sightlineLine
                    required property string proximityLine
                    required property string acousticLine
                    required property string consLine

                    width: candidatesList.width
                    height: Math.max(Theme.sp(110), cabCol.implicitHeight + 20)
                    radius: 6
                    color: Skin.card
                    border.color: Skin.rule
                    border.width: 1

                    Column {
                        id: cabCol
                        anchors.left: parent.left
                        anchors.right: removeCabTap.left
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.margins: 10
                        spacing: 3

                        Row {
                            spacing: 8

                            Rectangle {
                                width: scoreBadgeText.implicitWidth + 14
                                height: Math.max(22, Math.ceil(Theme.sp(20)))
                                radius: 4
                                color: cabRow.score >= 82
                                    ? Skin.luggageRoomy
                                    : (cabRow.score >= 68 ? Skin.luggageNear : Skin.luggageOver)

                                Text {
                                    id: scoreBadgeText
                                    anchors.centerIn: parent
                                    text: cabRow.scoreBadgeLine
                                    color: Skin.frame
                                    font.family: Skin.fontSans
                                    font.pixelSize: Theme.sp(11)
                                    font.weight: Font.Bold
                                }
                            }
                        }

                        Text {
                            width: parent.width
                            text: cabRow.headlineLine
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(14)
                            font.weight: Font.DemiBold
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: cabRow.verticalNoiseLine
                            color: Skin.ink
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: cabRow.sightlineLine
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: cabRow.motionLine
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: cabRow.proximityLine
                            color: Skin.muted
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            wrapMode: Text.WordWrap
                        }

                        Text {
                            width: parent.width
                            text: cabRow.acousticLine
                            color: cabRow.consLine.length > 0 ? Skin.intownTooFar : Skin.intownFit
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            wrapMode: Text.WordWrap
                        }
                    }

                    Text {
                        id: removeCabTap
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
                            onClicked: Plan.removeCabinCandidate(cabRow.candidateId)
                        }
                    }
                }
            }
        }
    }
}
