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

    property real amount: 100.0
    property string baseCurrency: "USD"
    property string targetCurrency: "EUR"
    property bool showWhy: false

    readonly property real convertedAmount: CurrencyConverter.convert(amount, baseCurrency, targetCurrency)

    function swapCurrencies() {
        var temp = root.baseCurrency
        root.baseCurrency = root.targetCurrency
        root.targetCurrency = temp
    }

    function setBaseAmount(val) {
        root.amount = val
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

        // Header Row
        Item {
            width: parent.width
            height: 24

            Text {
                text: "EXCHANGE RATE"
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
                font.bold: true
                color: Skin.inkMuted
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
            }

            Rectangle {
                id: whyButton
                width: 24
                height: 24
                radius: 12
                color: Skin.surface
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
                    color: Skin.inkMuted
                }

                MouseArea {
                    id: whyMouseArea
                    anchors.fill: parent
                    onClicked: {
                        root.showWhy = !root.showWhy
                    }
                }
            }
        }

        // Hero Conversion Display
        Rectangle {
            width: parent.width
            implicitHeight: heroCol.implicitHeight + 16
            radius: 6
            color: Skin.surface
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
                    text: root.amount.toFixed(2) + " " + root.baseCurrency + "  =  " + root.convertedAmount.toFixed(2) + " " + root.targetCurrency
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(18)
                    font.bold: true
                    color: Skin.ink
                    horizontalAlignment: Text.AlignHCenter
                }

                Text {
                    width: parent.width
                    text: "Rate: 1 USD = 0.91 EUR · 0.80 GBP · 1.35 CAD"
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    color: Skin.inkMuted
                    horizontalAlignment: Text.AlignHCenter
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
                    width: (contentCol.width - 68 - 32) / 4
                    height: 32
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
                        onClicked: {
                            root.setBaseAmount(presetBtn.modelData)
                        }
                    }
                }
            }

            Rectangle {
                id: swapBtn
                width: 68
                height: 32
                radius: 4
                color: Skin.surface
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
                    onClicked: {
                        root.swapCurrencies()
                    }
                }
            }
        }

        // Offline Baseline Why Callout
        Rectangle {
            id: whyCallout
            width: parent.width
            visible: root.showWhy
            implicitHeight: whyCalloutText.implicitHeight + 16
            radius: 6
            color: Skin.surface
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
                text: "Offline baseline rates for planning. Verify live quotes before commercial exchanges."
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
                color: Skin.inkMuted
                wrapMode: Text.Wrap
            }
        }
    }
}
