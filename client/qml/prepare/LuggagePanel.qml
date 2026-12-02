pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Prepare

Column {
    id: panel
    spacing: 12

    property bool isMetric: true
    signal metricChosen(bool metric)
    signal explain(string title, string body)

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
                color: panel.isMetric ? Skin.tabChoiceOn : Skin.tabChoiceOff
                border.color: Skin.rule
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: "kg"
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    color: panel.isMetric ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: panel.metricChosen(true)
                }
            }

            Rectangle {
                objectName: "unitLb"
                width: 34
                height: 22
                radius: 11
                color: !panel.isMetric ? Skin.tabChoiceOn : Skin.tabChoiceOff
                border.color: Skin.rule
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: "lb"
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    color: !panel.isMetric ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: panel.metricChosen(false)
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
                onClicked: panel.explain("Luggage", Prepare.luggageWhyLine)
            }
        }
    }

    component LuggageBarRow: Rectangle {
        id: barRow
        property string tag: ""
        property string bagName: ""
        property string weightText: ""
        property real ratio: 0
        property bool isOver: false
        property bool nearLimit: false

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
            text: barRow.weightText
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
                width: barRow.ratio * (track.width - 2)
                color: barRow.isOver ? Skin.luggageOver
                                     : barRow.nearLimit ? Skin.luggageNear
                                     : Skin.luggageRoomy
            }
        }
    }

    component LuggageWeighInCard: Column {
        id: luggageList
        spacing: 6

        LuggageBarRow {
            width: luggageList.width
            tag: "checked"
            bagName: LuggageCalc.bagLabel("checked")
            weightText: Prepare.checkedWeightLine
            ratio: Prepare.luggageRatio
            nearLimit: Prepare.checkedNearLimit
            isOver: LuggageCalc.isCheckedOver
        }

        LuggageBarRow {
            width: luggageList.width
            tag: "carryOn"
            bagName: LuggageCalc.bagLabel("carryon")
            weightText: Prepare.carryOnWeightLine
            ratio: Prepare.carryOnLuggageRatio
            nearLimit: Prepare.carryOnNearLimit
            isOver: LuggageCalc.isCarryOnOver
        }
    }

    LuggageWeighInCard {
        width: parent.width
    }
}
