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

    property real billAmount: 35.0
    property string currency: "EUR"
    property string category: "taxi"
    property bool showWhy: false

    readonly property real tipAmount: CurrencyConverter.suggestedTip(billAmount, currency, category)
    readonly property real totalAmount: billAmount + tipAmount
    readonly property string etiquetteText: CurrencyConverter.etiquetteRule(currency, category)

    function setBillAmount(val) {
        root.billAmount = val
    }

    function setCategory(cat) {
        root.category = cat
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
                text: "TIPPING ETIQUETTE"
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

        // Bill Amount Steppers Row
        Row {
            width: parent.width
            spacing: 8

            Text {
                text: "Bill (" + root.currency + "):"
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
                color: Skin.ink
                anchors.verticalCenter: parent.verticalCenter
            }

            Repeater {
                model: [15, 25, 35, 50, 75]
                delegate: Rectangle {
                    id: billBtn
                    required property int modelData
                    width: 44
                    height: 28
                    radius: 4
                    color: root.billAmount === billBtn.modelData ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: String(billBtn.modelData)
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.bold: root.billAmount === billBtn.modelData
                        color: root.billAmount === billBtn.modelData ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            root.setBillAmount(billBtn.modelData)
                        }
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
                height: 32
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
                    onClicked: {
                        root.setCategory("taxi")
                    }
                }
            }

            Rectangle {
                id: diningBtn
                width: (contentCol.width - 8) / 2
                height: 32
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
                    onClicked: {
                        root.setCategory("dining")
                    }
                }
            }
        }

        // Output Result Section
        Rectangle {
            width: parent.width
            implicitHeight: outputCol.implicitHeight + 16
            radius: 6
            color: Skin.surface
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

                Item {
                    width: parent.width
                    height: 20

                    Text {
                        text: "Tip: " + root.tipAmount.toFixed(2) + " " + root.currency
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(15)
                        font.bold: true
                        color: Skin.ink
                        anchors.left: parent.left
                    }

                    Text {
                        text: "Total: " + root.totalAmount.toFixed(2) + " " + root.currency
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(15)
                        font.bold: true
                        color: Skin.ink
                        anchors.right: parent.right
                    }
                }

                Text {
                    id: ruleText
                    width: parent.width
                    text: root.etiquetteText
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    color: Skin.inkMuted
                    wrapMode: Text.Wrap
                }
            }
        }

        // Why Callout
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
                text: "Tipping rules reflect local customs in port destinations. Round up for taxis; table service is discretionary."
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
                color: Skin.inkMuted
                wrapMode: Text.Wrap
            }
        }
    }
}
