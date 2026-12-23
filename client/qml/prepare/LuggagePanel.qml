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

    Item {
        width: parent.width
        height: Math.max(30, Math.ceil(Theme.sp(24)))

        Text {
            anchors.left: parent.left
            anchors.verticalCenter: parent.verticalCenter
            text: "Luggage"
            color: Skin.ink
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(16)
            font.bold: true
        }

        Rectangle {
            id: syncPackBtn
            objectName: "syncLuggageBtn"
            anchors.right: unitRow.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            width: syncPackLabel.implicitWidth + 14
            height: Math.max(26, Math.ceil(Theme.sp(22)))
            radius: 11
            color: Skin.card
            border.color: Skin.rule
            border.width: 1

            Text {
                id: syncPackLabel
                anchors.centerIn: parent
                text: Prepare.syncFromPackLabel
                color: Skin.navy
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
            }

            MouseArea {
                anchors.fill: parent
                onClicked: Prepare.syncLuggageFromPack()
            }
        }

        Row {
            id: unitRow
            anchors.right: luggageHelp.left
            anchors.rightMargin: 10
            anchors.verticalCenter: parent.verticalCenter
            spacing: 4

            Rectangle {
                objectName: "unitKg"
                width: Math.max(34, Math.ceil(Theme.sp(28)))
                height: Math.max(24, Math.ceil(Theme.sp(20)))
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
                width: Math.max(34, Math.ceil(Theme.sp(28)))
                height: Math.max(24, Math.ceil(Theme.sp(20)))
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
        property string limitText: ""
        property real ratio: 0
        property bool isOver: false
        property bool nearLimit: false
        signal stepDown()
        signal stepUp()

        objectName: barRow.tag + "Row"
        height: Math.max(66, Math.ceil(Theme.sp(56)))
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
            width: parent.width - 170
        }

        Row {
            id: stepperRow
            anchors.right: weightReadout.left
            anchors.rightMargin: 8
            anchors.top: parent.top
            anchors.topMargin: 4
            spacing: 4

            Rectangle {
                objectName: barRow.tag + "LimitMinus"
                width: Math.max(24, Math.ceil(Theme.sp(20)))
                height: Math.max(22, Math.ceil(Theme.sp(18)))
                radius: 4
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: Prepare.minusLimitLabel
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: barRow.stepDown()
                }
            }

            Text {
                anchors.verticalCenter: parent.verticalCenter
                text: barRow.limitText
                color: Skin.muted
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
            }

            Rectangle {
                objectName: barRow.tag + "LimitPlus"
                width: Math.max(24, Math.ceil(Theme.sp(20)))
                height: Math.max(22, Math.ceil(Theme.sp(18)))
                radius: 4
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: Prepare.plusLimitLabel
                    color: Skin.ink
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: barRow.stepUp()
                }
            }
        }

        Text {
            id: weightReadout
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
            limitText: Prepare.checkedLimitLine
            ratio: Prepare.luggageRatio
            nearLimit: Prepare.checkedNearLimit
            isOver: LuggageCalc.isCheckedOver
            onStepDown: Prepare.setCheckedLimitKg(Prepare.checkedLimitKg - 1.0)
            onStepUp: Prepare.setCheckedLimitKg(Prepare.checkedLimitKg + 1.0)
        }

        LuggageBarRow {
            width: luggageList.width
            tag: "carryOn"
            bagName: LuggageCalc.bagLabel("carryon")
            weightText: Prepare.carryOnWeightLine
            limitText: Prepare.carryOnLimitLine
            ratio: Prepare.carryOnLuggageRatio
            nearLimit: Prepare.carryOnNearLimit
            isOver: LuggageCalc.isCarryOnOver
            onStepDown: Prepare.setCarryOnLimitKg(Prepare.carryOnLimitKg - 1.0)
            onStepUp: Prepare.setCarryOnLimitKg(Prepare.carryOnLimitKg + 1.0)
        }
    }

    LuggageWeighInCard {
        width: parent.width
    }
}
