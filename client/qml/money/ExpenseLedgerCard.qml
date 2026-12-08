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

    property int draftAmount: 25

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
            height: 24

            Text {
                text: "EXPENSES"
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(12)
                font.bold: true
                color: Skin.muted
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
            }

            Text {
                objectName: "expenseTotalLabel"
                text: Money.expenseTotalLine
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                font.bold: true
                color: Skin.ink
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
            }
        }

        Row {
            width: parent.width
            spacing: 8

            Repeater {
                model: [10, 25, 50, 100]
                delegate: Rectangle {
                    id: amtBtn
                    required property int modelData
                    width: (contentCol.width - 68 - 32) / 4
                    height: 32
                    radius: 4
                    color: root.draftAmount === amtBtn.modelData ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.centerIn: parent
                        text: String(amtBtn.modelData)
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: root.draftAmount === amtBtn.modelData
                        color: root.draftAmount === amtBtn.modelData ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.draftAmount = amtBtn.modelData
                    }
                }
            }

            Rectangle {
                id: addExpenseBtn
                objectName: "addExpenseBtn"
                width: 68
                height: 32
                radius: 4
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                Text {
                    anchors.centerIn: parent
                    text: "+ " + Money.targetCurrency
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    font.bold: true
                    color: Skin.ink
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: Money.addExpense(root.draftAmount, Money.targetCurrency, "")
                }
            }
        }

        Column {
            width: parent.width
            spacing: 6
            visible: Money.expenseCount > 0

            Repeater {
                model: Money.expenses
                delegate: Rectangle {
                    id: expRow
                    required property var modelData
                    width: contentCol.width
                    height: 34
                    radius: 6
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        text: String(expRow.modelData.labelLine)
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        color: Skin.ink
                        elide: Text.ElideRight
                        width: parent.width - 140
                    }

                    Text {
                        anchors.right: removeHit.left
                        anchors.rightMargin: 6
                        anchors.verticalCenter: parent.verticalCenter
                        text: String(expRow.modelData.amountLine)
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: true
                        color: Skin.ink
                    }

                    Item {
                        id: removeHit
                        width: 28
                        height: parent.height
                        anchors.right: parent.right

                        Text {
                            anchors.centerIn: parent
                            text: "×"
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(14)
                            color: Skin.muted
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: Money.removeExpense(String(expRow.modelData.id))
                        }
                    }
                }
            }
        }
    }
}
