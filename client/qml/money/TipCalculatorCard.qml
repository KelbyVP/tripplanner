pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Money

Rectangle {
    id: root
    width: parent ? parent.width : 360
    implicitHeight: contentCol.implicitHeight + 32
    radius: 8
    color: Skin.card
    border.color: Skin.rule
    border.width: 1

    readonly property real billAmount: Money.tipBill
    readonly property string currency: Money.tipCurrency
    readonly property string category: Money.tipCategory
    property bool showWhy: false

    readonly property string etiquetteText: Money.tipEtiquetteLine

    function setBillAmount(val) {
        Money.setTipBill(val)
        billInput.text = String(val)
    }

    function setCategory(cat) {
        Money.setTipCategory(cat)
    }

    function commitCustomBill() {
        const parsed = parseFloat(billInput.text)
        if (!isNaN(parsed) && parsed > 0)
            Money.setTipBill(parsed)
    }

    Column {
        id: contentCol
        anchors {
            left: parent.left
            right: parent.right
            top: parent.top
            margins: 16
        }
        spacing: 12

        Item {
            width: parent.width
            height: Math.max(24, Math.ceil(Theme.sp(22)))

            Text {
                text: "TIPPING ETIQUETTE"
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
                font.bold: true
                color: Skin.muted
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
            }

            Rectangle {
                id: whyButton
                width: Math.max(24, Math.ceil(Theme.sp(22)))
                height: Math.max(24, Math.ceil(Theme.sp(22)))
                radius: 12
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter

                Text {
                    anchors.centerIn: parent
                    text: "?"
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    font.bold: true
                    color: Skin.muted
                }

                MouseArea {
                    id: whyMouseArea
                    anchors.fill: parent
                    onClicked: root.showWhy = !root.showWhy
                }
            }
        }

        // Currency Selector Chips
        Flow {
            objectName: "tipCurrencyFlow"
            width: parent.width
            spacing: 6

            Repeater {
                model: Money.supportedCurrencies
                delegate: Rectangle {
                    id: currChip
                    required property string modelData
                    width: currChipLabel.implicitWidth + 16
                    height: Math.max(28, Math.ceil(Theme.sp(24)))
                    radius: 4
                    color: root.currency === currChip.modelData ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: currChipLabel
                        anchors.centerIn: parent
                        text: currChip.modelData
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.bold: root.currency === currChip.modelData
                        color: root.currency === currChip.modelData ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Money.setTipCurrency(currChip.modelData)
                    }
                }
            }
        }

        // Custom Bill Free-Form Entry
        Row {
            width: parent.width
            spacing: 8

            Text {
                id: billTag
                text: Money.billLabel
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
                color: Skin.ink
                anchors.verticalCenter: parent.verticalCenter
            }

            Rectangle {
                width: contentCol.width - billTag.implicitWidth - 8
                height: Math.max(32, Math.ceil(Theme.sp(28)))
                radius: 4
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                TextInput {
                    id: billInput
                    objectName: "tipBillInput"
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    verticalAlignment: TextInput.AlignVCenter
                    text: String(Money.tipBill)
                    inputMethodHints: Qt.ImhFormattedNumbersOnly
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                    color: Skin.ink
                    onTextEdited: root.commitCustomBill()
                    onEditingFinished: root.commitCustomBill()
                }
            }
        }

        // Preset Bill Amount Steppers
        Flow {
            width: parent.width
            spacing: 8

            Repeater {
                model: [15, 25, 35, 50, 75]
                delegate: Rectangle {
                    id: billBtn
                    required property int modelData
                    width: Math.max(46, billBtnText.implicitWidth + 18)
                    height: Math.max(28, Math.ceil(Theme.sp(24)))
                    radius: 4
                    color: root.billAmount === billBtn.modelData ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: billBtnText
                        anchors.centerIn: parent
                        text: String(billBtn.modelData)
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.bold: root.billAmount === billBtn.modelData
                        color: root.billAmount === billBtn.modelData ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.setBillAmount(billBtn.modelData)
                    }
                }
            }
        }

        // Category Toggle Row
        Row {
            width: parent.width
            spacing: 8

            Rectangle {
                id: taxiBtn
                width: (contentCol.width - 8) / 2
                height: Math.max(32, Math.ceil(Theme.sp(28)))
                radius: 4
                color: root.category === "taxi" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                border.color: Skin.rule
                border.width: 1

                Row {
                    anchors.centerIn: parent
                    spacing: 6

                    Text {
                        text: "🚖"
                        font.pixelSize: Theme.sp(13)
                    }

                    Text {
                        text: "Taxi"
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: root.category === "taxi"
                        color: root.category === "taxi" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }
                }

                MouseArea {
                    id: taxiMouseArea
                    anchors.fill: parent
                    onClicked: root.setCategory("taxi")
                }
            }

            Rectangle {
                id: diningBtn
                width: (contentCol.width - 8) / 2
                height: Math.max(32, Math.ceil(Theme.sp(28)))
                radius: 4
                color: root.category === "dining" ? Skin.tabChoiceOn : Skin.tabChoiceOff
                border.color: Skin.rule
                border.width: 1

                Row {
                    anchors.centerIn: parent
                    spacing: 6

                    Text {
                        text: "🍽️"
                        font.pixelSize: Theme.sp(13)
                    }

                    Text {
                        text: "Dining"
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: root.category === "dining"
                        color: root.category === "dining" ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }
                }

                MouseArea {
                    id: diningMouseArea
                    anchors.fill: parent
                    onClicked: root.setCategory("dining")
                }
            }
        }

        // Output Result Section
        Rectangle {
            width: parent.width
            implicitHeight: outputCol.implicitHeight + 16
            radius: 6
            color: Skin.kraft
            border.color: Skin.rule
            border.width: 1

            Column {
                id: outputCol
                anchors {
                    left: parent.left
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                    margins: 12
                }
                spacing: 6

                Flow {
                    width: parent.width
                    spacing: 12

                    Text {
                        text: Money.tipLine
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(15)
                        font.bold: true
                        color: Skin.ink
                    }

                    Text {
                        text: Money.totalLine
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(15)
                        font.bold: true
                        color: Skin.ink
                    }
                }

                Text {
                    id: ruleText
                    width: parent.width
                    text: root.etiquetteText
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    color: Skin.muted
                    wrapMode: Text.Wrap
                }
            }
        }

        Rectangle {
            id: whyCallout
            width: parent.width
            visible: root.showWhy
            implicitHeight: whyCalloutText.implicitHeight + 16
            radius: 6
            color: Skin.kraft
            border.color: Skin.rule
            border.width: 1

            Text {
                id: whyCalloutText
                anchors {
                    left: parent.left
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                    margins: 10
                }
                text: Money.tipWhyLine
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
                color: Skin.muted
                wrapMode: Text.Wrap
            }
        }
    }
}
