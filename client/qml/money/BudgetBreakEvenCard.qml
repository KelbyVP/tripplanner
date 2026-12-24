pragma ComponentBehavior: Bound
import QtQuick
import TripPlanner.Skin
import TripPlanner.Money

Rectangle {
    id: root
    objectName: "budgetBreakEvenCard"
    width: parent ? parent.width : 360
    implicitHeight: contentCol.implicitHeight + 32
    radius: 8
    color: Skin.card
    border.color: Skin.rule
    border.width: 1

    property string selectedCategory: "dining"

    function applyCategoryBudget() {
        const val = parseFloat(categoryBudgetInput.text)
        if (!isNaN(val) && val >= 0)
            Money.setCategoryBudgetUsd(root.selectedCategory, val)
    }

    function applyObcCredit() {
        const val = parseFloat(obcCreditInput.text)
        if (!isNaN(val) && val >= 0)
            Money.setObcCreditUsd(val)
    }

    component StepPill: Rectangle {
        id: pill
        property string tag: ""
        signal minusClicked()
        signal plusClicked()

        width: pillRow.implicitWidth + 16
        height: Math.max(28, Math.ceil(Theme.sp(24)))
        radius: 4
        color: Skin.kraft
        border.color: Skin.rule
        border.width: 1

        Row {
            id: pillRow
            anchors.centerIn: parent
            spacing: 6

            Text {
                text: "-"
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                font.bold: true
                color: Skin.navy
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -4
                    onClicked: pill.minusClicked()
                }
            }

            Text {
                text: pill.tag
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(11)
                color: Skin.ink
            }

            Text {
                text: "+"
                font.family: Skin.fontSans
                font.pixelSize: Theme.sp(13)
                font.bold: true
                color: Skin.navy
                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -4
                    onClicked: pill.plusClicked()
                }
            }
        }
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

        // Section 1: Trip Budget Plan vs Actual
        Text {
            text: Money.budgetCardTitle
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            font.bold: true
            color: Skin.muted
        }

        Text {
            objectName: "budgetSummaryLabel"
            width: parent.width
            text: Money.budgetSummaryLine
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(14)
            font.bold: true
            color: Skin.ink
            wrapMode: Text.WordWrap
        }

        Rectangle {
            id: overallBar
            width: parent.width
            height: 10
            radius: 3
            color: Skin.kraft
            clip: true

            Rectangle {
                width: overallBar.width * Money.budgetProgress
                height: parent.height
                color: Money.budgetOverLimit
                       ? Skin.luggageOver
                       : (Money.budgetNearLimit ? Skin.luggageNear : Skin.luggageRoomy)
            }
        }

        // Category Budget Editor
        Flow {
            width: parent.width
            spacing: 6

            Repeater {
                model: Money.expenseCategories
                delegate: Rectangle {
                    id: budgetCatChip
                    required property string modelData
                    width: budgetCatText.implicitWidth + 14
                    height: Math.max(26, Math.ceil(Theme.sp(22)))
                    radius: 4
                    color: root.selectedCategory === budgetCatChip.modelData ? Skin.tabChoiceOn : Skin.tabChoiceOff
                    border.color: Skin.rule
                    border.width: 1

                    Text {
                        id: budgetCatText
                        anchors.centerIn: parent
                        text: budgetCatChip.modelData
                        font.family: Skin.fontSans
                        font.pixelSize: Theme.sp(11)
                        font.bold: root.selectedCategory === budgetCatChip.modelData
                        color: root.selectedCategory === budgetCatChip.modelData ? Skin.tabChoiceOnText : Skin.tabChoiceOffText
                    }

                    MouseArea {
                        anchors.fill: parent
                        onClicked: root.selectedCategory = budgetCatChip.modelData
                    }
                }
            }
        }

        Row {
            width: parent.width
            spacing: 8

            Rectangle {
                width: contentCol.width - setCatBudgetBtn.width - 8
                height: Math.max(30, Math.ceil(Theme.sp(26)))
                radius: 4
                color: Skin.kraft
                border.color: Skin.rule
                border.width: 1

                Text {
                    anchors.left: parent.left
                    anchors.leftMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    visible: categoryBudgetInput.text.length === 0
                    text: "USD"
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    color: Skin.muted
                }

                TextInput {
                    id: categoryBudgetInput
                    objectName: "categoryBudgetInput"
                    anchors.fill: parent
                    anchors.leftMargin: 8
                    anchors.rightMargin: 8
                    verticalAlignment: TextInput.AlignVCenter
                    inputMethodHints: Qt.ImhFormattedNumbersOnly
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    color: Skin.ink
                }
            }

            Rectangle {
                id: setCatBudgetBtn
                objectName: "setCategoryBudgetBtn"
                width: Math.max(54, setCatBtnText.implicitWidth + 20)
                height: Math.max(30, Math.ceil(Theme.sp(26)))
                radius: 4
                color: Skin.tabChoiceOn
                border.color: Skin.rule
                border.width: 1

                Text {
                    id: setCatBtnText
                    anchors.centerIn: parent
                    text: Money.applyLabel
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    font.bold: true
                    color: Skin.tabChoiceOnText
                }

                MouseArea {
                    anchors.fill: parent
                    onClicked: root.applyCategoryBudget()
                }
            }
        }

        Column {
            width: parent.width
            spacing: 4

            Repeater {
                model: Money.categoryBudgetRows
                delegate: Text {
                    id: catBudgetLine
                    required property var modelData
                    width: contentCol.width
                    text: String(catBudgetLine.modelData.summaryLine)
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    color: Skin.ink
                    wrapMode: Text.WordWrap
                }
            }
        }

        // Section 2: Onboard Credit (OBC) Tracker
        Rectangle {
            width: parent.width
            implicitHeight: obcCol.implicitHeight + 20
            radius: 6
            color: Skin.kraft
            border.color: Skin.rule
            border.width: 1

            Column {
                id: obcCol
                anchors {
                    left: parent.left
                    right: parent.right
                    top: parent.top
                    margins: 10
                }
                spacing: 8

                Text {
                    objectName: "obcSummaryLabel"
                    width: parent.width
                    text: Money.obcSummaryLine
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    font.bold: true
                    color: Skin.ink
                    wrapMode: Text.WordWrap
                }

                Row {
                    width: parent.width
                    spacing: 8

                    Rectangle {
                        width: obcCol.width - setObcBtn.width - 8
                        height: Math.max(30, Math.ceil(Theme.sp(26)))
                        radius: 4
                        color: Skin.card
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            anchors.left: parent.left
                            anchors.leftMargin: 8
                            anchors.verticalCenter: parent.verticalCenter
                            visible: obcCreditInput.text.length === 0
                            text: "OBC"
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            color: Skin.muted
                        }

                        TextInput {
                            id: obcCreditInput
                            objectName: "obcCreditInput"
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            inputMethodHints: Qt.ImhFormattedNumbersOnly
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(12)
                            color: Skin.ink
                        }
                    }

                    Rectangle {
                        id: setObcBtn
                        objectName: "setObcBtn"
                        width: Math.max(54, setObcText.implicitWidth + 20)
                        height: Math.max(30, Math.ceil(Theme.sp(26)))
                        radius: 4
                        color: Skin.tabChoiceOn
                        border.color: Skin.rule
                        border.width: 1

                        Text {
                            id: setObcText
                            anchors.centerIn: parent
                            text: Money.applyLabel
                            font.family: Skin.fontSans
                            font.pixelSize: Theme.sp(11)
                            font.bold: true
                            color: Skin.tabChoiceOnText
                        }

                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.applyObcCredit()
                        }
                    }
                }
            }
        }

        // Section 3: NCL Free at Sea / More at Sea Break-Even Calculators
        Text {
            text: Money.nclSectionTitle
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            font.bold: true
            color: Skin.muted
        }

        Text {
            width: parent.width
            text: Money.voyagePartyLine
            font.family: Skin.fontSans
            font.pixelSize: Theme.sp(12)
            color: Skin.ink
        }

        Flow {
            width: parent.width
            spacing: 6

            StepPill {
                tag: "Days"
                onMinusClicked: Money.setVoyageDays(Money.voyageDays - 1)
                onPlusClicked: Money.setVoyageDays(Money.voyageDays + 1)
            }
            StepPill {
                tag: "Guests"
                onMinusClicked: Money.setPartyCount(Money.partyCount - 1)
                onPlusClicked: Money.setPartyCount(Money.partyCount + 1)
            }
            StepPill {
                tag: "Cocktails"
                onMinusClicked: Money.setCocktailsPerDay(Math.max(0, Money.cocktailsPerDay - 1))
                onPlusClicked: Money.setCocktailsPerDay(Money.cocktailsPerDay + 1)
            }
            StepPill {
                tag: "Wine"
                onMinusClicked: Money.setWinePerDay(Math.max(0, Money.winePerDay - 1))
                onPlusClicked: Money.setWinePerDay(Money.winePerDay + 1)
            }
            StepPill {
                tag: "Beer"
                onMinusClicked: Money.setBeerPerDay(Math.max(0, Money.beerPerDay - 1))
                onPlusClicked: Money.setBeerPerDay(Money.beerPerDay + 1)
            }
            StepPill {
                tag: "Coffee"
                onMinusClicked: Money.setCoffeeSodaPerDay(Math.max(0, Money.coffeeSodaPerDay - 1))
                onPlusClicked: Money.setCoffeeSodaPerDay(Money.coffeeSodaPerDay + 1)
            }
            StepPill {
                tag: "Meals"
                onMinusClicked: Money.setSpecialtyMeals(Math.max(0, Money.specialtyMeals - 1))
                onPlusClicked: Money.setSpecialtyMeals(Money.specialtyMeals + 1)
            }
            StepPill {
                tag: "Wi-Fi"
                onMinusClicked: Money.setDailyWifiMinutes(Math.max(0, Money.dailyWifiMinutes - 15))
                onPlusClicked: Money.setDailyWifiMinutes(Money.dailyWifiMinutes + 15)
            }
        }

        Rectangle {
            width: parent.width
            implicitHeight: nclVerdictCol.implicitHeight + 20
            radius: 6
            color: Skin.kraft
            border.color: Skin.rule
            border.width: 1

            Column {
                id: nclVerdictCol
                anchors {
                    left: parent.left
                    right: parent.right
                    top: parent.top
                    margins: 10
                }
                spacing: 6

                Text {
                    width: parent.width
                    text: Money.drinkMixLine
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    color: Skin.muted
                    wrapMode: Text.WordWrap
                }

                Text {
                    objectName: "drinkVerdictLabel"
                    width: parent.width
                    text: Money.drinkPackageVerdictLine
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(14)
                    font.bold: true
                    color: Skin.navy
                    wrapMode: Text.WordWrap
                }

                Text {
                    width: parent.width
                    text: Money.drinkPackageDetailLine
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    color: Skin.ink
                    wrapMode: Text.WordWrap
                }

                Text {
                    width: parent.width
                    text: Money.diningWifiMixLine
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    color: Skin.muted
                    wrapMode: Text.WordWrap
                }

                Text {
                    objectName: "diningVerdictLabel"
                    width: parent.width
                    text: Money.diningVerdictLine
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    font.bold: true
                    color: Skin.ink
                    wrapMode: Text.WordWrap
                }

                Text {
                    objectName: "wifiVerdictLabel"
                    width: parent.width
                    text: Money.wifiVerdictLine
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    font.bold: true
                    color: Skin.ink
                    wrapMode: Text.WordWrap
                }

                Text {
                    objectName: "serviceChargeLabel"
                    width: parent.width
                    text: Money.serviceChargeLine
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    color: Skin.ink
                    wrapMode: Text.WordWrap
                }
            }
        }

        // Section 4: EU Waters VAT Advisory
        Rectangle {
            objectName: "euVatBox"
            width: parent.width
            implicitHeight: vatCol.implicitHeight + 20
            radius: 6
            color: Skin.kraft
            border.color: Skin.rule
            border.width: 1

            Column {
                id: vatCol
                anchors {
                    left: parent.left
                    right: parent.right
                    top: parent.top
                    margins: 10
                }
                spacing: 4

                Text {
                    text: Money.euVatSectionTitle
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(11)
                    font.bold: true
                    color: Skin.muted
                }

                Text {
                    objectName: "euVatAdvisoryLabel"
                    width: parent.width
                    text: Money.euVatAdvisoryLine
                    font.family: Skin.fontSans
                    font.pixelSize: Theme.sp(12)
                    font.bold: Money.euVatAppliesVoyageWide
                    color: Skin.ink
                    wrapMode: Text.WordWrap
                }
            }
        }
    }
}
