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

    property real draftAmount: 25
    property string draftCurrency: Money.targetCurrency
    property string draftCategory: "dining"
    property string draftPaidBy: "Kelby"
    property string draftSplitRule: "even"
    property bool draftIsCash: false

    function effectiveAmount() {
        const parsed = parseFloat(expenseAmountInput.text)
        return (!isNaN(parsed) && parsed > 0) ? parsed : root.draftAmount
    }

    function submitExpense() {
        const amt = root.effectiveAmount()
        if (amt <= 0)
            return
        Money.addDetailedExpense(amt,
                                 root.draftCurrency,
                                 expenseNoteInput.text,
                                 expenseDateInput.text,
                                 root.draftCategory,
                                 root.draftPaidBy,
                                 [],
                                 root.draftIsCash,
                                 expenseReceiptInput.text,
                                 root.draftSplitRule)
        expenseNoteInput.text = ""
        expenseReceiptInput.text = ""
    }

    Column {
        id: contentCol
        anchors {
            left: parent.left
            right: parent.right
            top: parent.top
            margins: 16
        }
        spacing: 10

        Item {
            width: parent.width
            height: Math.max(24, Math.ceil(Theme.sp(22)))

            Text {
                text: Money.expensesHeaderLabel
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

        // Amount Input + Presets Row
        Row {
            width: parent.width
            spacing: 6

            Rectangle {
                width: Math.max(76, Math.ceil(Theme.sp(72)))
                height: Math.max(32, Math.ceil(Theme.sp(28)))
                radius: 4
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                TextInput {
                    id: expenseAmountInput
                    objectName: "expenseAmountInput"
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    verticalAlignment: TextInput.AlignVCenter
                    text: String(root.draftAmount)
                    inputMethodHints: Qt.ImhFormattedNumbersOnly
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    color: Skin.ink
                }
            }

            Repeater {
                model: [10, 25, 50, 100]
                delegate: Rectangle {
                    id: amtBtn
                    required property int modelData
                    width: Math.max(36, amtText.implicitWidth + 14)
                    height: Math.max(32, Math.ceil(Theme.sp(28)))
                    radius: 4
                    color: root.draftAmount === amtBtn.modelData ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: amtText
                        anchors.centerIn: parent
                        text: String(amtBtn.modelData)
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.bold: root.draftAmount === amtBtn.modelData
                        color: root.draftAmount === amtBtn.modelData ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            root.draftAmount = amtBtn.modelData
                            expenseAmountInput.text = String(amtBtn.modelData)
                        }
                    }
                }
            }
        }

        // Currency Picker Chips
        Flow {
            objectName: "expenseCurrencyFlow"
            width: parent.width
            spacing: 6

            Repeater {
                model: Money.supportedCurrencies
                delegate: Rectangle {
                    id: expCurrChip
                    required property string modelData
                    width: expCurrText.implicitWidth + 14
                    height: Math.max(26, Math.ceil(Theme.sp(22)))
                    radius: 4
                    color: root.draftCurrency === expCurrChip.modelData ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: expCurrText
                        anchors.centerIn: parent
                        text: expCurrChip.modelData
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.bold: root.draftCurrency === expCurrChip.modelData
                        color: root.draftCurrency === expCurrChip.modelData ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.draftCurrency = expCurrChip.modelData
                    }
                }
            }
        }

        // Note & Date Inputs
        Row {
            width: parent.width
            spacing: 8

            Rectangle {
                width: (contentCol.width - 8) * 0.62
                height: Math.max(32, Math.ceil(Theme.sp(28)))
                radius: 4
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    visible: expenseNoteInput.text.length === 0
                    text: "Note"
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    color: Skin.muted
                }

                TextInput {
                    id: expenseNoteInput
                    objectName: "expenseNoteInput"
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    verticalAlignment: TextInput.AlignVCenter
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    color: Skin.ink
                }
            }

            Rectangle {
                width: (contentCol.width - 8) * 0.38
                height: Math.max(32, Math.ceil(Theme.sp(28)))
                radius: 4
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    visible: expenseDateInput.text.length === 0
                    text: "Date"
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    color: Skin.muted
                }

                TextInput {
                    id: expenseDateInput
                    objectName: "expenseDateInput"
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    verticalAlignment: TextInput.AlignVCenter
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    color: Skin.ink
                }
            }
        }

        // Category Chips
        Flow {
            objectName: "expenseCategoryFlow"
            width: parent.width
            spacing: 6

            Repeater {
                model: Money.expenseCategories
                delegate: Rectangle {
                    id: catChip
                    required property string modelData
                    width: catText.implicitWidth + 14
                    height: Math.max(26, Math.ceil(Theme.sp(22)))
                    radius: 4
                    color: root.draftCategory === catChip.modelData ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: catText
                        anchors.centerIn: parent
                        text: catChip.modelData
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.bold: root.draftCategory === catChip.modelData
                        color: root.draftCategory === catChip.modelData ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.draftCategory = catChip.modelData
                    }
                }
            }
        }

        // Payer Chips (Kelby, Jill, Clint, Dawnell)
        Flow {
            objectName: "expensePayerFlow"
            width: parent.width
            spacing: 6

            Repeater {
                model: Money.travelerNames
                delegate: Rectangle {
                    id: payerChip
                    required property string modelData
                    width: payerText.implicitWidth + 14
                    height: Math.max(26, Math.ceil(Theme.sp(22)))
                    radius: 4
                    color: root.draftPaidBy === payerChip.modelData ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: payerText
                        anchors.centerIn: parent
                        text: payerChip.modelData
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.bold: root.draftPaidBy === payerChip.modelData
                        color: root.draftPaidBy === payerChip.modelData ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.draftPaidBy = payerChip.modelData
                    }
                }
            }
        }

        // Split Rule Chips + Cash Toggle
        Flow {
            objectName: "expenseSplitFlow"
            width: parent.width
            spacing: 6

            Repeater {
                model: Money.splitRuleChoices
                delegate: Rectangle {
                    id: splitChip
                    required property string modelData
                    width: splitText.implicitWidth + 14
                    height: Math.max(26, Math.ceil(Theme.sp(22)))
                    radius: 4
                    color: root.draftSplitRule === splitChip.modelData ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: splitText
                        anchors.centerIn: parent
                        text: splitChip.modelData
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.bold: root.draftSplitRule === splitChip.modelData
                        color: root.draftSplitRule === splitChip.modelData ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.draftSplitRule = splitChip.modelData
                    }
                }
            }

            Rectangle {
                objectName: "expenseCashToggle"
                width: cashLabel.implicitWidth + 16
                height: Math.max(26, Math.ceil(Theme.sp(22)))
                radius: 4
                color: root.draftIsCash ? Skin.actionButtonOn : Skin.actionButtonOff
                border.color: Skin.rule
                border.width: 1

                Text {
                    id: cashLabel
                    anchors.centerIn: parent
                    text: Money.cashToggleLabel
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    font.bold: root.draftIsCash
                    color: root.draftIsCash ? Skin.actionButtonOnText : Skin.actionButtonOffText
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: root.draftIsCash = !root.draftIsCash
                }
            }
        }

        // Optional Receipt Photo Path + Add Button
        Row {
            width: parent.width
            spacing: 8

            Rectangle {
                width: contentCol.width - addExpenseBtn.width - 8
                height: Math.max(32, Math.ceil(Theme.sp(28)))
                radius: 4
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    visible: expenseReceiptInput.text.length === 0
                    text: "Receipt"
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    color: Skin.muted
                }

                TextInput {
                    id: expenseReceiptInput
                    objectName: "expenseReceiptInput"
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    verticalAlignment: TextInput.AlignVCenter
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    color: Skin.ink
                }
            }

            Rectangle {
                id: addExpenseBtn
                objectName: "addExpenseBtn"
                width: Math.max(96, addBtnText.implicitWidth + 20)
                height: Math.max(32, Math.ceil(Theme.sp(28)))
                radius: 4
                color: Skin.actionButtonOn
                border.color: Skin.rule
                border.width: 1

                Text {
                    id: addBtnText
                    anchors.centerIn: parent
                    text: Money.addExpenseActionLabel
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    font.bold: true
                    color: Skin.actionButtonOnText
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: root.submitExpense()
                }
            }
        }

        // Ledger Rows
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
                    implicitHeight: Math.max(38, rowLeftCol.implicitHeight + 12)
                    radius: 6
                    color: Skin.kraft
                    border.color: Skin.rule
                    border.width: 1

                    Column {
                        id: rowLeftCol
                        anchors.left: parent.left
                        anchors.leftMargin: 10
                        anchors.right: rowAmountText.left
                        anchors.rightMargin: 8
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 2

                        Text {
                            width: parent.width
                            text: String(expRow.modelData.labelLine)
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            color: Skin.ink
                            elide: Text.ElideRight
                        }

                        Text {
                            width: parent.width
                            visible: String(expRow.modelData.metaLine).length > 0
                            text: String(expRow.modelData.metaLine)
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(10)
                            color: Skin.muted
                            elide: Text.ElideRight
                        }
                    }

                    Text {
                        id: rowAmountText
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
                        width: Math.max(28, Math.ceil(Theme.sp(24)))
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

        // Multi-Person Settle-Up Summary Card
        Rectangle {
            objectName: "settleUpSection"
            width: parent.width
            visible: Money.hasSettleUp
            implicitHeight: settleCol.implicitHeight + 20
            radius: 6
            color: Skin.kraft
            border.color: Skin.rule
            border.width: 1

            Column {
                id: settleCol
                anchors {
                    left: parent.left
                    right: parent.right
                    top: parent.top
                    margins: 10
                }
                spacing: 6

                Text {
                    text: Money.settleUpTitle
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    font.bold: true
                    color: Skin.navy
                }

                Repeater {
                    model: Money.settleUpLines
                    delegate: Text {
                        id: settleLine
                        required property string modelData
                        width: settleCol.width
                        text: settleLine.modelData
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(12)
                        font.bold: true
                        color: Skin.ink
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }
}
