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

    readonly property real amount: Money.exchangeAmount
    readonly property string baseCurrency: Money.baseCurrency
    readonly property string targetCurrency: Money.targetCurrency
    property bool showWhy: false

    function swapCurrencies() {
        Money.swapExchangeCurrencies()
    }

    function setBaseAmount(val) {
        Money.setExchangeAmount(val)
        amountInput.text = String(val)
    }

    function commitCustomAmount() {
        const parsed = parseFloat(amountInput.text)
        if (!isNaN(parsed) && parsed > 0)
            Money.setExchangeAmount(parsed)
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
                text: "EXCHANGE RATE"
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

        Rectangle {
            width: parent.width
            implicitHeight: heroCol.implicitHeight + 16
            radius: 6
            color: Skin.kraft
            border.color: Skin.rule
            border.width: 1

            Column {
                id: heroCol
                anchors {
                    left: parent.left
                    right: parent.right
                    verticalCenter: parent.verticalCenter
                    margins: 12
                }
                spacing: 4

                Text {
                    id: heroText
                    width: parent.width
                    text: Money.convertedLine
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(18)
                    font.bold: true
                    color: Skin.ink
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                }

                Text {
                    width: parent.width
                    text: Money.rateSummaryLine
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    color: Skin.muted
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                }
            }
        }

        // Free-form custom numeric amount entry
        Row {
            width: parent.width
            spacing: 8

            Text {
                id: amtTag
                text: "Amount"
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
                color: Skin.muted
                anchors.verticalCenter: parent.verticalCenter
            }

            Rectangle {
                width: contentCol.width - amtTag.implicitWidth - 8
                height: Math.max(32, Math.ceil(Theme.sp(28)))
                radius: 4
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                TextInput {
                    id: amountInput
                    objectName: "exchangeAmountInput"
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    verticalAlignment: TextInput.AlignVCenter
                    text: String(Money.exchangeAmount)
                    inputMethodHints: Qt.ImhFormattedNumbersOnly
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(13)
                    color: Skin.ink
                    onTextEdited: root.commitCustomAmount()
                    onEditingFinished: root.commitCustomAmount()
                }
            }
        }

        // Base Currency Selector Chips
        Flow {
            objectName: "baseCurrencyFlow"
            width: parent.width
            spacing: 6

            Text {
                text: "From"
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
                color: Skin.muted
                height: Math.max(28, Math.ceil(Theme.sp(24)))
                verticalAlignment: Text.AlignVCenter
            }

            Repeater {
                model: Money.supportedCurrencies
                delegate: Rectangle {
                    id: baseChip
                    required property string modelData
                    width: baseChipText.implicitWidth + 16
                    height: Math.max(28, Math.ceil(Theme.sp(24)))
                    radius: 4
                    color: root.baseCurrency === baseChip.modelData ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: baseChipText
                        anchors.centerIn: parent
                        text: baseChip.modelData
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.bold: root.baseCurrency === baseChip.modelData
                        color: root.baseCurrency === baseChip.modelData ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Money.setBaseCurrency(baseChip.modelData)
                    }
                }
            }
        }

        // Target Currency Selector Chips
        Flow {
            objectName: "targetCurrencyFlow"
            width: parent.width
            spacing: 6

            Text {
                text: "To"
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
                color: Skin.muted
                height: Math.max(28, Math.ceil(Theme.sp(24)))
                verticalAlignment: Text.AlignVCenter
            }

            Repeater {
                model: Money.supportedCurrencies
                delegate: Rectangle {
                    id: targetChip
                    required property string modelData
                    width: targetChipText.implicitWidth + 16
                    height: Math.max(28, Math.ceil(Theme.sp(24)))
                    radius: 4
                    color: root.targetCurrency === targetChip.modelData ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: targetChipText
                        anchors.centerIn: parent
                        text: targetChip.modelData
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.bold: root.targetCurrency === targetChip.modelData
                        color: root.targetCurrency === targetChip.modelData ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: Money.setTargetCurrency(targetChip.modelData)
                    }
                }
            }
        }

        // Quick Preset Steppers & Swap Row
        Row {
            width: parent.width
            spacing: 8

            Repeater {
                model: [10, 50, 100, 250]
                delegate: Rectangle {
                    id: presetBtn
                    required property int modelData
                    width: (contentCol.width - 72 - 32) / 4
                    height: Math.max(32, Math.ceil(Theme.sp(28)))
                    radius: 4
                    color: root.amount === presetBtn.modelData ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: String(presetBtn.modelData)
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: root.amount === presetBtn.modelData
                        color: root.amount === presetBtn.modelData ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.setBaseAmount(presetBtn.modelData)
                    }
                }
            }

            Rectangle {
                id: swapBtn
                width: 72
                height: Math.max(32, Math.ceil(Theme.sp(28)))
                radius: 4
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                Row {
                    anchors.centerIn: parent
                    spacing: 4

                    Text {
                        text: "⇄"
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(13)
                        color: Skin.ink
                    }

                    Text {
                        text: "Swap"
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.bold: true
                        color: Skin.ink
                    }
                }

                MouseArea {
                    id: swapMouseArea
                    anchors.fill: parent
                    onClicked: root.swapCurrencies()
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
                text: Money.exchangeWhyLine
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
                color: Skin.muted
                wrapMode: Text.Wrap
            }
        }
    }
}
